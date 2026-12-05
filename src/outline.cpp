#include "outline.h"
#include "sidebarmenu.h"
#include <algorithm>

namespace {
constexpr int headingUuidProperty=QTextFormat::UserProperty+15;
struct HeadingIdentity : QTextBlockUserData {
    explicit HeadingIdentity(QString id):id(std::move(id)) {}
    QString id;
};

class HeadingTree final : public QTreeWidget {
public:
    HeadingTree() {
        gap.setDuration(115);
        gap.setEasingCurve(QEasingCurve::OutCubic);
        gap.setStartValue(0); gap.setEndValue(12);
        connect(&gap,&QVariantAnimation::valueChanged,this,[this](const QVariant &value){
            if(!gapRow.isValid()) return;
            if(auto *row=itemFromIndex(gapRow)) row->setSizeHint(0,QSize(0,baseHeight+value.toInt()));
        });
        edgeScroll.setInterval(45);
        connect(&edgeScroll,&QTimer::timeout,this,[this]{
            auto *bar=verticalScrollBar();
            bar->setValue(bar->value()+scrollDirection*bar->singleStep());
        });
    }
    std::function<void(QString,QString,bool)> moved;
    std::function<void(QString)> clicked;
protected:
    void startDrag(Qt::DropActions actions) override {
        if(!grip || !pressed.isValid() || dragDropMode()!=InternalMove) return;
        auto *row=itemFromIndex(pressed);
        setCurrentItem(row);
        row->setSelected(true);
        pressed=QPersistentModelIndex();
        QTreeWidget::startDrag(actions);
        edgeScroll.stop(); target.clear(); clearGap(); viewport()->update();
    }
    void mousePressEvent(QMouseEvent *e) override {
        const auto pos=e->position().toPoint();
        origin=pos;
        grip=pos.x()>viewport()->width()-27;
        auto *row=itemAt(pos);
        pressed=e->button()==Qt::LeftButton && row && pos.x()>=visualItemRect(row).left()?indexFromItem(row):QModelIndex();
        QTreeWidget::mousePressEvent(e);
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if(grip && pressed.isValid() && e->buttons().testFlag(Qt::LeftButton) && dragDropMode()==InternalMove
                && (e->position().toPoint()-origin).manhattanLength()>=QApplication::startDragDistance()) {
            startDrag(Qt::MoveAction);
            return;
        }
        QTreeWidget::mouseMoveEvent(e);
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        const auto match=pressed.isValid() && indexAt(e->position().toPoint())==pressed;
        const auto id=match?pressed.data(Qt::UserRole).toString():QString();
        pressed=QPersistentModelIndex();
        QTreeWidget::mouseReleaseEvent(e);
        if(e->button()==Qt::LeftButton && !id.isEmpty()) clicked(id);
    }
    void drawRow(QPainter *p,const QStyleOptionViewItem &opt,const QModelIndex &index) const override {
        auto content=opt;
        if(index==gapRow) {
            if(below) content.rect.setHeight(baseHeight);
            else content.rect.setTop(content.rect.bottom()-baseHeight+1);
        }
        QTreeWidget::drawRow(p,content,index);
        if(dragDropMode()!=InternalMove || !opt.state.testFlag(QStyle::State_MouseOver)) return;
        p->save(); p->setPen(palette().color(QPalette::PlaceholderText));
        p->drawText(QRect(viewport()->width()-23,content.rect.y(),20,content.rect.height()),Qt::AlignCenter,"⠿");
        p->restore();
    }
    void dragMoveEvent(QDragMoveEvent *e) override {
        const int y=e->position().toPoint().y();
        scrollDirection=y<18?-1:y>viewport()->height()-18?1:0;
        if(scrollDirection && !edgeScroll.isActive()) edgeScroll.start();
        else if(!scrollDirection) edgeScroll.stop();
        const auto *from=currentItem();
        const auto *to=itemAt(e->position().toPoint());
        if(from && to && from!=to && from->data(0,Qt::UserRole+1)==to->data(0,Qt::UserRole+1)) {
            const auto idx=indexFromItem(to);
            const auto rect=visualItemRect(to);
            const int center=idx==gapRow?(below?rect.top()+baseHeight/2:rect.bottom()-baseHeight/2):rect.center().y();
            const bool after=e->position().y()>center;
            if(idx!=gapRow || after!=below) {
                clearGap();
                gapRow=idx; baseHeight=visualItemRect(to).height(); below=after;
                gap.start();
            }
            target=to->data(0,Qt::UserRole).toString();
            e->acceptProposedAction();
        } else {e->ignore(); target.clear();clearGap();}
        viewport()->update();
    }
    void dragLeaveEvent(QDragLeaveEvent *e) override {
        edgeScroll.stop(); target.clear(); clearGap(); viewport()->update(); QTreeWidget::dragLeaveEvent(e);
    }
    void paintEvent(QPaintEvent *e) override {
        QTreeWidget::paintEvent(e);
        if(target.isEmpty()) return;
        for(QTreeWidgetItemIterator it(this);*it;++it) if((*it)->data(0,Qt::UserRole)==target) {
            const auto rect=visualItemRect(*it);
            const int y=below?rect.bottom():rect.top();
            QPainter p(viewport());
            p.setPen(QPen(palette().highlight().color(),2));
            p.drawLine(rect.left()+2,y,viewport()->width()-6,y);
            break;
        }
    }
    void dropEvent(QDropEvent *e) override {
        const auto *from=currentItem();
        const auto *to=itemAt(e->position().toPoint());
        const bool after=to && indexFromItem(to)==gapRow ? below : to && e->position().y()>visualItemRect(to).center().y();
        edgeScroll.stop(); target.clear(); clearGap(); viewport()->update();
        if(!from || !to || from==to || e->source()!=this || from->data(0,Qt::UserRole+1)!=to->data(0,Qt::UserRole+1)) {e->ignore();return;}
        const QString source=from->data(0,Qt::UserRole).toString();
        const QString target=to->data(0,Qt::UserRole).toString();
        e->setDropAction(Qt::MoveAction); e->accept();
        QTimer::singleShot(0,this,[this,source,target,after]{moved(source,target,after);});
    }
private:
    void clearGap() {
        gap.stop();
        if(gapRow.isValid()) {
            auto *row=itemFromIndex(gapRow);
            gapRow=QPersistentModelIndex();
            if(row) row->setSizeHint(0,QSize());
        }
    }
    QTimer edgeScroll;
    int scrollDirection=0;
    QVariantAnimation gap;
    QPersistentModelIndex gapRow,pressed;
    QPoint origin;
    int baseHeight=0;
    bool grip=false,below=false;
    QString target;
};
}

QString headingId(const Object &object,int block) {
    const auto stored=object.headingIds.value(block);
    if(!stored.isEmpty()) return stored;
    static const QUuid scope("{d23e8af1-f58a-41e9-9bbc-7ac77cb4febd}");
    return QUuid::createUuidV5(scope,(object.id+":"+QString::number(block)).toUtf8()).toString(QUuid::WithoutBraces);
}
void restoreHeadingIds(QTextDocument &text,const Object &object) {
    for(auto block=text.begin();block.isValid();block=block.next()) {
        auto format=block.blockFormat();
        if(format.headingLevel()<=0 && !object.headingIds.contains(block.blockNumber())) continue;
        const auto id=headingId(object,block.blockNumber());
        block.setUserData(new HeadingIdentity(id));
        format.setProperty(headingUuidProperty,id);
        QTextCursor(block).setBlockFormat(format);
    }
    text.clearUndoRedoStacks();
}
QMap<int,QString> captureHeadingIds(QTextDocument &text) {
    QMap<int,QString> ids;
    QSet<QString> seen;
    for(auto block=text.begin();block.isValid();block=block.next()) {
        auto *identity=dynamic_cast<HeadingIdentity*>(block.userData());
        const int level=block.blockFormat().headingLevel();
        if(!identity && level>=1 && level<=3) {
            const auto prior=block.blockFormat().stringProperty(headingUuidProperty);
            identity=new HeadingIdentity(prior.isEmpty() || seen.contains(prior)?uid():prior);
            block.setUserData(identity);
        }
        if(identity) { ids[block.blockNumber()]=identity->id; seen.insert(identity->id); }
    }
    return ids;
}
bool hasHeadingStyles(const Object &object) {
    static const QRegularExpression tag(R"(<h[1-3](?:\s|>))",QRegularExpression::CaseInsensitiveOption);
    return tag.match(object.html).hasMatch();
}
void applyHeadingLevel(QTextCursor &cursor,int level) {
    cursor.beginEditBlock();
    cursor.clearSelection();
    auto block=cursor.blockFormat();
    block.setHeadingLevel(level);
    if(level>0 && !block.hasProperty(headingUuidProperty)) block.setProperty(headingUuidProperty,uid());
    cursor.setBlockFormat(block);
    QTextCharFormat style;
    style.setFontPointSize(level==0?12:level==1?24:level==2?19:15);
    style.setFontWeight(level?QFont::Bold:QFont::Normal);
    cursor.movePosition(QTextCursor::StartOfBlock);
    cursor.movePosition(QTextCursor::EndOfBlock,QTextCursor::KeepAnchor);
    cursor.mergeCharFormat(style);
    cursor.clearSelection();
    cursor.endEditBlock();
}
QVector<Heading> orderHeadings(QVector<Heading> entries,const QStringList &order) {
    QHash<QString,int> ranks;
    for(const auto &id:order) if(!ranks.contains(id)) ranks.insert(id,ranks.size());
    const int end=ranks.size();
    std::stable_sort(entries.begin(),entries.end(),[&](const Heading &a,const Heading &b){
        return ranks.value(a.id,end)<ranks.value(b.id,end);
    });
    return entries;
}

OutlinePanel::OutlinePanel(QWidget *parent):QWidget(parent) {
    auto *layout=new QVBoxLayout(this); layout->setContentsMargins(0,0,0,0);
    auto *backButton=new QPushButton("‹  Wszystkie notatki");
    connect(backButton,&QPushButton::clicked,this,&OutlinePanel::back);
    layout->addWidget(backButton);
    caption=new QLabel; caption->setObjectName("section"); caption->setWordWrap(true);
    caption->setTextFormat(Qt::PlainText); layout->addWidget(caption);
    search=new QLineEdit; search->setPlaceholderText("Szukaj nagłówków…"); search->setClearButtonEnabled(true);
    layout->addWidget(search);
    sort=new QComboBox;
    sort->addItems({"Kolejność ręczna","Położenie na planszy","Alfabetycznie","Kolejność utworzenia"});
    sort->setAccessibleName("Sortuj nagłówki");
    layout->addWidget(sort);
    auto *row=new QHBoxLayout; layout->addLayout(row);
    count=new QLabel; count->setObjectName("subtle"); row->addWidget(count,1);
    auto *headings=new HeadingTree; tree=headings;
    for(const bool expand:{true,false}) {
        auto *button=new QToolButton;
        button->setText(expand?"⌄":"⌃");
        const QString tip=expand?"Rozwiń wszystkie":"Zwiń wszystkie";
        button->setToolTip(tip); button->setAccessibleName(tip); row->addWidget(button);
        connect(button,&QToolButton::clicked,this,[this,expand]{
            if(expand) tree->expandAll(); else tree->collapseAll();
            storeView();
        });
    }
    tree->setObjectName("outline"); tree->setHeaderHidden(true); tree->setIndentation(12);
    tree->setAnimated(true); tree->setMouseTracking(true); tree->viewport()->setMouseTracking(true); tree->setAutoScroll(true);
    tree->setDropIndicatorShown(false); tree->setDefaultDropAction(Qt::MoveAction);
    tree->setContextMenuPolicy(Qt::CustomContextMenu);
    layout->addWidget(tree,1);
    headings->moved=[this](QString a,QString b,bool after){emit reorder(a,b,after);};
    connect(tree,&QTreeWidget::customContextMenuRequested,this,&OutlinePanel::menu);
    connect(tree,&QTreeWidget::itemActivated,this,[this](QTreeWidgetItem *item){
        last=item->data(0,Qt::UserRole).toString(); storeView(); emit jump(last);
    });
    headings->clicked=[this](QString id){last=id;storeView();emit jump(last);};
    connect(tree,&QTreeWidget::itemExpanded,this,[this]{storeView();});
    connect(tree,&QTreeWidget::itemCollapsed,this,[this]{storeView();});
    connect(search,&QLineEdit::textChanged,this,[this]{rebuild();});
    connect(sort,&QComboBox::currentIndexChanged,this,[this]{
        if(!key.isEmpty()) QSettings().setValue(key+"/sort",sort->currentIndex());
        rebuild();
    });
}
void OutlinePanel::showNote(const QString &name) {
    const QSignalBlocker searchBlock(search),sortBlock(sort);
    if(key==name) return;
    key=name;
    search->clear();
    QSettings settings;
    last=settings.value(key+"/last").toString();
    collapsed=settings.value(key+"/collapsed").toStringList();
    sort->setCurrentIndex(qBound(0,settings.value(key+"/sort").toInt(),3));
}
void OutlinePanel::display(QString title,QVector<Heading> rows,const DocumentManager &doc) {
    caption->setText(title);
    entries=std::move(rows);
    manual=doc.outlineOrder;
    creation=doc.headingCreation;
    const auto hidden=doc.hiddenHeadings;
    entries.removeIf([&](const Heading &h){return hidden.contains(h.id);});
    rebuild();
}
void OutlinePanel::storeView() {
    if(key.isEmpty()) return;
    if(search->text().isEmpty()) {
        for(QTreeWidgetItemIterator it(tree);*it;++it) if((*it)->childCount()) {
            const auto id=(*it)->data(0,Qt::UserRole).toString();
            collapsed.removeAll(id);
            if(!(*it)->isExpanded()) collapsed.append(id);
        }
    }
    QSettings settings;
    settings.setValue(key+"/last",last);
    settings.setValue(key+"/collapsed",collapsed);
}
void OutlinePanel::rebuild() {
    QSignalBlocker block(tree);
    const int scroll=tree->verticalScrollBar()->value();
    tree->clear();
    tree->setDragDropMode(sort->currentIndex()==0 && search->text().isEmpty()?QAbstractItemView::InternalMove:QAbstractItemView::NoDragDrop);
    const auto ordered=orderHeadings(orderHeadings(entries,creation),manual);
    QHash<QString,QVector<Heading>> children;
    QVector<Heading> parents;
    for(const auto &h:ordered) {
        while(!parents.isEmpty() && parents.last().level>=h.level) parents.removeLast();
        children[parents.isEmpty()?QString():parents.last().id].append(h);
        parents.append(h);
    }
    QHash<QString,int> ranks;
    for(const auto &id:creation) ranks.insert(id,ranks.size());
    int hits=0;
    std::function<bool(const Heading &,QTreeWidgetItem*)> add=[&](const Heading &h,QTreeWidgetItem *parent){
        auto *item=parent?new QTreeWidgetItem(parent):new QTreeWidgetItem(tree);
        auto rows=children.value(h.id);
        const auto mode=sort->currentIndex();
        std::stable_sort(rows.begin(),rows.end(),[&](const Heading &a,const Heading &b){
            if(mode==1) return std::pair(a.sceneRect.y(),a.sceneRect.x())<std::pair(b.sceneRect.y(),b.sceneRect.x());
            if(mode==2) return a.text.localeAwareCompare(b.text)<0;
            if(mode==3) return ranks.value(a.id,ranks.size())<ranks.value(b.id,ranks.size());
            return false;
        });
        bool keep=search->text().isEmpty() || h.text.contains(search->text(),Qt::CaseInsensitive);
        if(keep && !h.id.isEmpty()) ++hits;
        for(const auto &child:rows) keep=add(child,item)||keep;
        if(!keep) {delete item;return false;}
        if(!h.id.isEmpty()) {
            item->setText(0,h.text); item->setToolTip(0,QString("H%1 · %2").arg(h.level).arg(h.text));
            item->setData(0,Qt::UserRole,h.id);
            item->setData(0,Qt::UserRole+1,h.level);
            item->setFlags(item->flags() & ~Qt::ItemIsDropEnabled);
            if(h.id==last) tree->setCurrentItem(item);
        }
        item->setExpanded(!search->text().isEmpty() || !collapsed.contains(h.id));
        return true;
    };
    Heading root;
    // Use an invisible root for the same ordering rules at every level.
    if(add(root,nullptr)) {
        auto *placeholder=tree->takeTopLevelItem(0);
        const auto rows=placeholder->takeChildren(); delete placeholder;
        tree->addTopLevelItems(rows);
    }
    for(QTreeWidgetItemIterator it(tree);*it;++it) {
        const auto id=(*it)->data(0,Qt::UserRole).toString();
        (*it)->setExpanded(!search->text().isEmpty() || !collapsed.contains(id));
        if(id==last) tree->setCurrentItem(*it);
    }
    count->setText(search->text().isEmpty()?QString("Nagłówki: %1").arg(entries.size()):QString("%1 / %2").arg(hits).arg(entries.size()));
    tree->verticalScrollBar()->setValue(scroll);
}
void OutlinePanel::menu(QPoint point) {
    auto *item=tree->itemAt(point);
    if(!item) return;
    const auto id=item->data(0,Qt::UserRole).toString();
    const auto name=item->text(0);
    SidebarMenu popup(this);
    auto *go=popup.action("Przejdź do nagłówka",QStyle::SP_ArrowForward);
    auto *edit=popup.action("Zmień nazwę",QStyle::SP_FileDialogDetailedView);
    auto *levels=popup.addMenu("Zmień poziom nagłówka");
    for(int n=1;n<=3;++n) levels->addAction(QString("H%1").arg(n),this,[this,id,n]{emit changeLevel(id,n);});
    auto *up=popup.action("Przenieś wyżej",QStyle::SP_ArrowUp);
    auto *down=popup.action("Przenieś niżej",QStyle::SP_ArrowDown);
    up->setEnabled(sort->currentIndex()==0);down->setEnabled(sort->currentIndex()==0);
    auto *expand=popup.addAction("Rozwiń podsekcje");
    auto *collapse=popup.addAction("Zwiń podsekcje");
    auto *remove=popup.removeAction("Usuń ze spisu nagłówków");
    const auto chosen=popup.exec(tree->viewport()->mapToGlobal(point));
    item=nullptr;
    for(QTreeWidgetItemIterator it(tree);*it;++it) if((*it)->data(0,Qt::UserRole)==id) {item=*it;break;}
    if(!item) return;
    if(chosen==go) {last=id;storeView();tree->setCurrentItem(item);emit jump(id);}
    else if(chosen==edit) {
        bool ok=false;
        const auto title=QInputDialog::getText(this,"Zmień nazwę nagłówka","Nazwa",QLineEdit::Normal,name,&ok).trimmed();
        if(ok && !title.isEmpty()) emit rename(id,title);
    } else if(chosen==expand || chosen==collapse) item->setExpanded(chosen==expand);
    else if(chosen==remove) emit hideHeading(id);
    else if(chosen==up || chosen==down) {
        const auto parent=item->parent();
        const int index=parent?parent->indexOfChild(item):tree->indexOfTopLevelItem(item);
        const int next=index+(chosen==up?-1:1);
        auto *other=next<0?nullptr:parent?parent->child(next):tree->topLevelItem(next);
        if(other) emit reorder(id,other->data(0,Qt::UserRole).toString(),chosen==down);
    }
}
