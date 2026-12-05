#include "conversations.h"

ConversationStore::ConversationStore(const QString &root):file(QDir(root).filePath("conversations.json")) {
    if(!QFileInfo::exists(file)) return;
    QFile input(file);
    if(input.open(QIODevice::ReadOnly)) state=QJsonDocument::fromJson(input.readAll()).object();
    readable=state["version"].toInt()==1 && state["seen"].isArray() && state["entries"].isObject();
    if(!readable) error="Nie można odczytać indeksu konwersacji.";
}
bool ConversationStore::commit(const QJsonObject &rows,const QJsonArray &seen) {
    if(!readable) return false;
    QJsonObject next=state;
    next["version"]=1; next["seen"]=seen; next["entries"]=rows;
    return write(next);
}
bool ConversationStore::write(QJsonObject next) {
    if(!readable) return false;
    QSaveFile out(file);
    const auto bytes=QJsonDocument(next).toJson();
    if(!out.open(QIODevice::WriteOnly) || out.write(bytes)!=bytes.size() || !out.commit()) {
        error="Nie udało się zapisać listy konwersacji."; return false;
    }
    state=next; error.clear(); return true;
}
bool ConversationStore::discover(const QStringList &notes) {
    if(!readable) return false;
    auto seen=state["seen"].toArray(); auto rows=entries();
    const auto oldSize=seen.size();
    QSet<QString> known;
    for(const auto &name : seen) known.insert(name.toString());
    for(const auto &name : notes) if(!known.contains(name)) {
        const auto id=QUuid::createUuid().toString(QUuid::WithoutBraces);
        rows[id]=QJsonObject{{"note",name},{"trashed",false}};
        known.insert(name); seen.append(name);
    }
    return oldSize==seen.size() || commit(rows,seen);
}
bool ConversationStore::change(const QString &id,const QString &field,const QJsonValue &value) {
    auto rows=entries();
    if(!rows.contains(id)) return false;
    auto row=rows[id].toObject(); row[field]=value; rows[id]=row;
    return commit(rows,state["seen"].toArray());
}
bool ConversationStore::rename(const QString &id,const QString &title) {
    return !title.trimmed().isEmpty() && change(id,"title",title.trimmed());
}
bool ConversationStore::setOption(const QString &note,const QString &conversation,const QString &key,const QJsonValue &value) {
    if(!conversation.isEmpty()) return change(conversation,key,value);
    auto next=state;
    auto notes=next["notes"].toObject();
    auto options=notes[note].toObject();
    options[key]=value; notes[note]=options; next["notes"]=notes;
    return write(next);
}
bool ConversationStore::trash(const QString &id,bool trashed) { return change(id,"trashed",trashed); }
bool ConversationStore::purge(const QStringList &ids) {
    auto rows=entries();
    for(const auto &id : ids) {
        if(!rows[id].toObject()["trashed"].toBool()) return false;
        rows.remove(id);
    }
    return commit(rows,state["seen"].toArray());
}

ConversationList::ConversationList(QWidget *parent):QListWidget(parent),more(new QToolButton(viewport())) {
    setMouseTracking(true); setTextElideMode(Qt::ElideRight);
    more->setText("⋯"); more->setAccessibleName("Opcje konwersacji"); more->setCursor(Qt::PointingHandCursor);
    more->setFixedSize(30,26); more->hide();
    connect(more,&QToolButton::clicked,this,[this]{
        if(hovered.isValid()) emit menuRequested(hovered.data(Qt::UserRole).toString(),more->mapToGlobal(QPoint(0,more->height())));
    });
    connect(model(),&QAbstractItemModel::modelReset,more,&QWidget::hide);
}
void ConversationList::mouseMoveEvent(QMouseEvent *e) {
    QListWidget::mouseMoveEvent(e);
    hovered=indexAt(e->pos());
    if(!hovered.isValid()) {more->hide();return;}
    const auto rect=visualRect(hovered);
    more->move(rect.right()-more->width()-2,rect.center().y()-more->height()/2);
    more->show(); more->raise();
}
void ConversationList::leaveEvent(QEvent *e) {
    QListWidget::leaveEvent(e);
    if(!more->underMouse()) more->hide();
}
void ConversationList::scrollContentsBy(int dx,int dy) {more->hide(); QListWidget::scrollContentsBy(dx,dy);}
void ConversationList::contextMenuEvent(QContextMenuEvent *e) {
    auto *row=e->reason()==QContextMenuEvent::Keyboard ? currentItem() : itemAt(e->pos());
    if(row) emit menuRequested(row->data(Qt::UserRole).toString(),
        e->reason()==QContextMenuEvent::Keyboard ? viewport()->mapToGlobal(visualItemRect(row).center()) : e->globalPos());
}
void ConversationList::animateRemoval(const QString &id) {
    // Animate a snapshot so a concurrent filter or refresh can rebuild the list safely.
    for(int i=0;i<count();++i) if(item(i)->data(Qt::UserRole)==id) {
        const auto rect=visualItemRect(item(i));
        if(!rect.intersects(viewport()->rect())) return;
        more->hide();
        auto *ghost=new QLabel(viewport()); ghost->setAttribute(Qt::WA_TransparentForMouseEvents);
        ghost->setPixmap(viewport()->grab(rect)); ghost->setGeometry(rect); ghost->show();
        auto *effect=new QGraphicsOpacityEffect(ghost); ghost->setGraphicsEffect(effect);
        auto *fade=new QPropertyAnimation(effect,"opacity",ghost);
        fade->setDuration(150); fade->setStartValue(1.); fade->setEndValue(0.);
        connect(fade,&QAbstractAnimation::finished,ghost,&QObject::deleteLater); fade->start();
        return;
    }
}
