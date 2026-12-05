#include "theme.h"

void ThemeManager::apply(QWidget &window,bool dark) {
    const QString bg=dark?"#1e2432":"#ffffff", sidebar=dark?"#242a3b":"#f2f4fb";
    const QString ink=dark?"#e3e8f7":"#24304c", muted=dark?"#a8b5d1":"#596887";
    const QString border=dark?"#39435b":"#e1e6f4", hover=dark?"#333e59":"#e9edfa";
    QPalette palette;
    palette.setColor(QPalette::Window,QColor(bg));
    palette.setColor(QPalette::Base,QColor(bg));
    palette.setColor(QPalette::WindowText,QColor(ink));
    palette.setColor(QPalette::Text,QColor(ink));
    palette.setColor(QPalette::Button,QColor(bg));
    palette.setColor(QPalette::ButtonText,QColor(ink));
    palette.setColor(QPalette::Highlight,QColor("#6670df"));
    palette.setColor(QPalette::HighlightedText,Qt::white);
    qApp->setPalette(palette);
    window.setStyleSheet(QString(R"(
        QWidget {color:%1; font-family:"Inter","DejaVu Sans",sans-serif; font-size:13px;}
        QMainWindow,QDialog,QMenu,QMessageBox,#top,#bottom {background:%2;}
        #sidebar {background:%3; border-right:1px solid %5;}
        #pdfPreview,#pdfPages {background:%3; border-radius:10px;}
        #pdfSheet {border:1px solid %5;}
        #top {border-bottom:1px solid %5;} #bottom {border-top:1px solid %5;}
        #floating {background:%2; border:1px solid %5; border-radius:15px;}
        #brand {font-size:23px; font-weight:750; color:%1;}
        #section,#subtle {color:%4;} #section {font-weight:650;}
        #title {font-size:17px; font-weight:650; border:0; background:transparent;}
        #toolbar {background:rgba(%7,242); border:1px solid %5; border-radius:15px;}
        QLineEdit,QComboBox,QSpinBox,QDoubleSpinBox,QPlainTextEdit {background:%2; border:1px solid %5; border-radius:8px; padding:7px;}
        QLineEdit:focus,QPlainTextEdit:focus {border:1px solid #7985ec;}
        QComboBox::drop-down {width:23px; border:0;}
        QDoubleSpinBox::up-button,QDoubleSpinBox::down-button {width:19px; border:0;}
        QAbstractScrollArea {border:0;} QGraphicsView {background:transparent;}
        QPushButton,QToolButton {background:transparent; border:1px solid transparent; border-radius:8px; padding:7px 10px;}
        QPushButton:hover,QToolButton:hover {background:%6;} QPushButton:checked,QToolButton:checked {background:%6; border-color:#8190ec;}
        QPushButton:disabled,QToolButton:disabled {color:%4;}
        #primary {background:#5965db; color:white; font-weight:650; padding:8px 13px;}
        #primary:hover {background:#6d76e4;} #primary:disabled {background:%5; color:%4;}
        QTreeWidget,QListWidget {background:transparent; outline:0;} QListWidget::item {padding-right:32px; border-radius:8px;} QTreeWidget::item {height:34px; border-radius:8px;}
        #outline::item { padding-right: 22px; }
        QTreeWidget::item:hover,QListWidget::item:hover,QMenu::item:selected {background:%6;}
        QTreeWidget::item:selected,QListWidget::item:selected {background:%6; color:%1;}
        QMenu {padding:5px; border:1px solid %5;} QMenu::item {padding:7px 26px 7px 12px; border-radius:5px;}
        QScrollBar:vertical {background:transparent;width:10px;} QScrollBar:horizontal {background:transparent;height:10px;}
        QScrollBar::handle {background:%5; border-radius:5px; min-height:24px;min-width:24px;}
        QScrollBar::add-line,QScrollBar::sub-line {width:0;height:0;}
    )").arg(ink,bg,sidebar,muted,border,hover,dark?"30,36,50":"255,255,255"));
}
CellColors ThemeManager::cell(bool dark) {
    if(dark) return {"#252526","#1e1e1e","#242428","#d4d4d4","#a0a0a0","#454549","#264f78","#ffffff",
                     "#569cd6","#ce9178","#82a96b","#b5cea8","#f48771","#35353b"};
    return {"#f7f7f9","#ffffff","#f4f4f6","#202020","#616161","#d4d4d8","#add6ff","#141414",
            "#0000a8","#a31515","#147014","#096659","#b42318","#e7e8ee"};
}
const QRegularExpression &ThemeManager::tokens() {
    static const QRegularExpression pattern(R"rx("(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|//.*|#.*|\b(?:fn|pub|mut|int|void|long|include|class|static|public|String|def|from|import|return|if|else|elif|for|while|in|do|done|then|fi|let|const|function|echo|print|true|false|None|self|new|struct|use|println|\d+(?:\.\d+)?)\b)rx");
    return pattern;
}
QString CellColors::token(const QString &text) const {
    if(text.startsWith("//") || text.startsWith('#')) return comment;
    if(text.startsWith('"') || text.startsWith('\'')) return string;
    if(text.front().isDigit()) return number;
    return keyword;
}
bool ThemeManager::failed(const QString &status) {
    return status!="Gotowa" && status!="W toku" && status!="Kod zakończenia 0";
}
void ThemeManager::transition(QWidget &window) {
    if(!window.isVisible()) return;
    auto *overlay=new QLabel(&window);
    overlay->setAttribute(Qt::WA_TransparentForMouseEvents);
    overlay->setPixmap(window.grab());
    overlay->setGeometry(window.rect());
    auto *effect=new QGraphicsOpacityEffect(overlay);
    overlay->setGraphicsEffect(effect);
    overlay->show(); overlay->raise();
    auto *fade=new QPropertyAnimation(effect,"opacity",overlay);
    fade->setDuration(150); fade->setStartValue(1.); fade->setEndValue(0.);
    QObject::connect(fade,&QAbstractAnimation::finished,overlay,&QObject::deleteLater);
    fade->start();
}
void ThemeManager::animateMenu(QMenu *menu) {
    auto *fade=new QPropertyAnimation(menu,"windowOpacity",menu);
    fade->setDuration(100); fade->setStartValue(.72); fade->setEndValue(1.);
    QObject::connect(menu,&QMenu::aboutToShow,fade,[fade]{fade->stop();fade->start();});
}
