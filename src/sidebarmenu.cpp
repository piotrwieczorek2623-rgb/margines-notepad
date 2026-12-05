#include "sidebarmenu.h"
#include "theme.h"

SidebarMenu::SidebarMenu(QWidget *parent):QMenu(parent) {
    setAttribute(Qt::WA_TranslucentBackground);
    setWindowFlag(Qt::FramelessWindowHint,true);
    setStyleSheet("QMenu {background:palette(window);color:palette(window-text);border:1px solid palette(mid);"
                  "border-radius:10px;padding:5px;} QMenu::item {padding:6px 26px;border-radius:6px;}");
    // Leave the native popup shadow enabled.
    ThemeManager::animateMenu(this);
}
QAction *SidebarMenu::action(const QString &name,QStyle::StandardPixmap icon) {
    return addAction(style()->standardIcon(icon),name);
}
QAction *SidebarMenu::removeAction(const QString &name) {
    addSeparator();
    destructive=action(name,QStyle::SP_TrashIcon);
    return destructive;
}
void SidebarMenu::paintEvent(QPaintEvent *event) {
    QMenu::paintEvent(event);
    if(!destructive) return;
    QStyleOptionMenuItem opt;
    initStyleOption(&opt,destructive);
    const auto rect=actionGeometry(destructive);
    opt.rect=rect;
    const auto red=palette().window().color().lightness()<128 ? QColor("#ff9991") : QColor("#ae252b");
    for(auto role : {QPalette::Text,QPalette::WindowText,QPalette::ButtonText,QPalette::HighlightedText})
        opt.palette.setColor(role,red);
    QPainter painter(this);
    painter.setClipRect(rect);
    painter.fillRect(rect,palette().window());
    style()->drawControl(QStyle::CE_MenuItem,&opt,&painter,this);
}

void renameInSidebar(QAbstractItemView *view,const QModelIndex &index,const QString &caption,
                     std::function<void(QString)> submit) {
    if(!index.isValid()) return;
    auto *edit=new QLineEdit(caption,view->viewport());
    edit->setAccessibleName("Nazwa elementu");
    edit->setGeometry(view->visualRect(index)); edit->show(); edit->raise();
    edit->setFocus(); edit->selectAll();
    auto *cancel=new QShortcut(QKeySequence(Qt::Key_Escape),edit);
    cancel->setContext(Qt::WidgetShortcut);
    QObject::connect(cancel,&QShortcut::activated,edit,&QWidget::close);
    edit->setAttribute(Qt::WA_DeleteOnClose);
    QObject::connect(edit,&QLineEdit::returnPressed,edit,[edit,submit]{
        const auto text=edit->text().trimmed();
        edit->close();
        if(!text.isEmpty()) submit(text);
    });
    QObject::connect(edit,&QLineEdit::editingFinished,edit,&QWidget::close);
}
