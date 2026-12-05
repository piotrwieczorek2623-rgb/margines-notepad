#pragma once
#include <QtWidgets>

class SidebarMenu : public QMenu {
public:
    explicit SidebarMenu(QWidget *parent);
    QAction *action(const QString &name,QStyle::StandardPixmap icon);
    QAction *removeAction(const QString &name);
protected:
    void paintEvent(QPaintEvent *event) override;
private:
    QAction *destructive=nullptr;
};

void renameInSidebar(QAbstractItemView *view,const QModelIndex &index,const QString &caption,
                     std::function<void(QString)> submit);
