#pragma once
#include <QtWidgets>

// This index owns sidebar entries only. Note paths are opaque references.
class ConversationStore {
public:
    explicit ConversationStore(const QString &root);
    bool discover(const QStringList &notes);
    bool rename(const QString &id,const QString &title);
    QJsonObject noteOptions(const QString &name) const { return state["notes"].toObject()[name].toObject(); }
    bool setOption(const QString &note,const QString &conversation,const QString &key,const QJsonValue &value);
    bool trash(const QString &id,bool trashed);
    bool purge(const QStringList &ids);
    QJsonObject entries() const { return state["entries"].toObject(); }
    QString error;
private:
    bool commit(const QJsonObject &entries,const QJsonArray &seen);
    bool write(QJsonObject next);
    bool change(const QString &id,const QString &field,const QJsonValue &value);
    QString file;
    QJsonObject state;
    bool readable=true;
};

class ConversationList final : public QListWidget {
    Q_OBJECT
public:
    explicit ConversationList(QWidget *parent=nullptr);
    void animateRemoval(const QString &id);
signals:
    void menuRequested(QString id,QPoint point);
protected:
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void scrollContentsBy(int dx,int dy) override;
private:
    QToolButton *more;
    QPersistentModelIndex hovered;
};
