#include "theme.h"
#include "celleditor.h"

namespace {
class Source final : public QPlainTextEdit {
public:
    std::function<void()> execute;
    bool numbered = true;
    Source() {
        setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        setLineWrapMode(NoWrap);
        setTabStopDistance(fontMetrics().horizontalAdvance(' ')*4);
    }
    void adjust() {
        setViewportMargins(numbered ? fontMetrics().horizontalAdvance(QString::number(blockCount()))+16 : 0,0,0,0);
        setFixedHeight(qBound(68, (blockCount()+1)*fontMetrics().lineSpacing()+18, 650));
        update();
    }
protected:
    bool event(QEvent *event) override {
        if(event->type()==QEvent::ShortcutOverride) {
            const auto *key=static_cast<QKeyEvent*>(event);
            if(key->key()==Qt::Key_Tab || key->key()==Qt::Key_Backtab ||
                key->key()==Qt::Key_Return || key->key()==Qt::Key_Enter) {
                event->accept();return true;
            }
        }
        if(event->type()==QEvent::KeyPress) {
            auto *key=static_cast<QKeyEvent*>(event);
            if(key->key()==Qt::Key_Tab || key->key()==Qt::Key_Backtab) {
                keyPressEvent(key);
                return true;
            }
        }
        return QPlainTextEdit::event(event);
    }
    void keyPressEvent(QKeyEvent *key) override {
        auto cursor=textCursor();
        const auto line=cursor.block().text();
        if(key->key()==Qt::Key_Return || key->key()==Qt::Key_Enter) {
            if(key->modifiers() & (Qt::ControlModifier|Qt::ShiftModifier)) {
                execute(); return;
            }
            const auto prefix=line.left(cursor.positionInBlock());
            const auto first=prefix.indexOf(QRegularExpression("\\S"));
            QString indent=prefix.left(first<0 ? prefix.size() : first);
            if(prefix.trimmed().endsWith(':') || prefix.trimmed().endsWith('{')) indent+="    ";
            cursor.insertText("\n"+indent); return;
        }
        if(key->key()==Qt::Key_Tab || key->key()==Qt::Key_Backtab) {
            const bool remove=key->key()==Qt::Key_Backtab || key->modifiers().testFlag(Qt::ShiftModifier);
            if(!remove && !cursor.hasSelection()) { cursor.insertText("    "); return; }
            auto block=document()->findBlock(cursor.selectionStart());
            const int last=document()->findBlock(qMax(cursor.selectionStart(),cursor.selectionEnd()-1)).blockNumber();
            cursor.beginEditBlock();
            while(block.isValid() && block.blockNumber()<=last) {
                QTextCursor start(block);
                if(remove) {
                    const auto text=block.text();
                    int count=text.startsWith('\t') ? 1 : 0;
                    while(count<4 && count<text.size() && text[count]==' ') ++count;
                    start.movePosition(QTextCursor::Right,QTextCursor::KeepAnchor,count);
                    start.removeSelectedText();
                } else start.insertText("    ");
                block=block.next();
            }
            cursor.endEditBlock(); return;
        }
        const QString opens="([{", closes=")]}";
        if(key->text().size()==1 && !key->modifiers().testFlag(Qt::ControlModifier)) {
            const int at=opens.indexOf(key->text());
            if(at>=0) {
                const QString selected=cursor.selectedText();
                cursor.insertText(opens.mid(at,1)+selected+closes.mid(at,1));
                cursor.movePosition(QTextCursor::Left);
                setTextCursor(cursor); return;
            }
            if(closes.contains(key->text()) && line.mid(cursor.positionInBlock(),1)==key->text()) {
                cursor.movePosition(QTextCursor::Right); setTextCursor(cursor); return;
            }
        }
        QPlainTextEdit::keyPressEvent(key);
    }
public:
    void paintNumbers(QPainter &p,int width) {
        auto block=firstVisibleBlock();
        while(block.isValid()) {
            const auto top=blockBoundingGeometry(block).translated(contentOffset()).top();
            if(top>height()) break;
            p.drawText(QRectF(0,top,width-4,fontMetrics().height()),Qt::AlignRight,QString::number(block.blockNumber()+1));
            block=block.next();
        }
    }
};
class Gutter final : public QWidget {
public:
    explicit Gutter(Source *s):QWidget(s),source(s) { setFont(s->font()); }
    void paintEvent(QPaintEvent *) override { QPainter painter(this); painter.setPen(palette().color(QPalette::PlaceholderText)); source->paintNumbers(painter,width()); }
private:
    Source *source;
};
class Highlight final : public QSyntaxHighlighter {
public:
    using QSyntaxHighlighter::QSyntaxHighlighter;
    CellColors colors=ThemeManager::cell(false);
    void highlightBlock(const QString &line) override {
        auto matches=ThemeManager::tokens().globalMatch(line);
        while(matches.hasNext()) {
            const auto match=matches.next();
            setFormat(match.capturedStart(),match.capturedLength(),QColor(colors.token(match.captured())));
        }
    }
};
}

CellEditor::CellEditor(const Object &o):seconds(o.seconds) {
    auto *layout=new QVBoxLayout(this);
    layout->setContentsMargins(8,6,8,6); layout->setSpacing(4);
    auto *bar=new QHBoxLayout;
    layout->addLayout(bar);
    language=new QComboBox;
    language->addItems({"Python","C","C++","JavaScript","Bash","Java","Rust"});
    language->setCurrentText(o.language);
    bar->addWidget(language);
    auto button=[&](QString text){ auto *b=new QToolButton; b->setText(text); bar->addWidget(b); return b; };
    auto control=[&](QString text,QString tip){
        auto *action=button(text);
        action->setToolTip(tip); action->setAccessibleName(tip); action->setFocusPolicy(Qt::NoFocus);
        return action;
    };
    connect(control("▶","Run · Uruchom (Ctrl+Enter lub Shift+Enter)"),&QToolButton::clicked,this,&CellEditor::execute);
    connect(control("■","Stop · Zatrzymaj"),&QToolButton::clicked,this,&CellEditor::stop);
    connect(control("↻","Reset Cell · Zresetuj komórkę"),&QToolButton::clicked,this,&CellEditor::reset);
    status=new QLabel; bar->addWidget(status,1);
    auto *more=button("⋯"); auto *menu=new QMenu(more);
    ThemeManager::animateMenu(menu); more->setMenu(menu); more->setPopupMode(QToolButton::InstantPopup);
    auto toggle=[&](QString text,bool on) {
        auto *action=menu->addAction(text); action->setCheckable(true); action->setChecked(on);
        connect(action,&QAction::toggled,this,&CellEditor::modified); return action;
    };
    shared=toggle("Shared Session · Python",o.shared);
    restartAction=menu->addAction("Restart Kernel",this,&CellEditor::restart);
    numbers=toggle("Numery wierszy",o.numbers);
    collapse=toggle("Zwiń wynik",o.collapsed);
    menu->addAction("Kopiuj wynik",this,[this]{QApplication::clipboard()->setText(output->toPlainText());});
    menu->addAction("Wyczyść wynik",this,[this]{output->clear(); emit modified();});
    menu->addAction("Limit czasu…",this,[this]{
        bool ok; int value=QInputDialog::getInt(this,"Limit czasu","Sekundy",seconds,1,120,1,&ok);
        if(ok) {seconds=value; emit modified();}
    });
    auto *input=new Source;
    source=input; source->setPlainText(o.label); layout->addWidget(source);
    syntax=new Highlight(source->document());
    auto updateLanguage=[=,this]{
        shared->setEnabled(language->currentText()=="Python");
        restartAction->setEnabled(shared->isEnabled());
        if(!shared->isEnabled()) shared->setChecked(false);
    };
    updateLanguage();
    connect(language,&QComboBox::currentTextChanged,this,[=,this]{updateLanguage();emit modified();});
    auto *gutter=new Gutter(input);
    auto resize=[=,this]{
        input->numbered=numbers->isChecked(); input->adjust();
        gutter->setGeometry(1,1,input->viewport()->x()-2,input->height()-2);
        gutter->setVisible(input->numbered); gutter->update();
    };
    connect(input,&QPlainTextEdit::updateRequest,gutter,[gutter]{gutter->update();});
    connect(numbers,&QAction::toggled,input,resize);
    connect(source,&QPlainTextEdit::textChanged,this,[=,this]{resize(); emit modified();});
    input->execute=[this]{emit execute();};
    output=new QPlainTextEdit; output->setReadOnly(true); output->setFont(input->font()); layout->addWidget(output);
    connect(collapse,&QAction::toggled,this,[this]{output->setVisible(!collapse->isChecked()&&!output->toPlainText().isEmpty());adjustSize();});
    for(auto *edit : {source,output}) {
        edit->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(edit,&QWidget::customContextMenuRequested,this,[this,edit](QPoint pos){
            std::unique_ptr<QMenu> menu(edit->createStandardContextMenu(pos));
            menu->setPalette(palette()); menu->setStyleSheet(styleSheet());
            ThemeManager::animateMenu(menu.get());
            menu->exec(edit->viewport()->mapToGlobal(pos));
        });
    }
    resize(); display(o);
}
void CellEditor::setDark(bool dark) {
    const auto c=ThemeManager::cell(dark);
    auto pal=QApplication::palette();
    pal.setColor(QPalette::Window,QColor(c.surface));
    pal.setColor(QPalette::Base,QColor(c.base));
    pal.setColor(QPalette::PlaceholderText,QColor(c.muted));
    for(auto role : {QPalette::WindowText,QPalette::Text,QPalette::ButtonText}) pal.setColor(role,QColor(c.ink));
    pal.setColor(QPalette::Highlight,QColor(c.selected));
    pal.setColor(QPalette::HighlightedText,QColor(c.selectionInk));
    setPalette(pal); setAutoFillBackground(true);
    output->setObjectName("cellOutput");
    setStyleSheet(QString("QPlainTextEdit,QComboBox,QMenu,QAbstractItemView {background:%1;color:%2;border:1px solid %3;"
        "selection-background-color:%4;selection-color:%5;} QPlainTextEdit {border-radius:5px;} "
        "QPlainTextEdit#cellOutput {background:%6;} QToolButton,QLabel {color:%2;} QToolButton:hover,QMenu::item:selected {background:%7;}"
        "QLabel[failed=true],QPlainTextEdit#cellOutput[failed=true] {color:%8;}").arg(c.base,c.ink,c.border,c.selected,c.selectionInk,c.output,c.hover,c.error));
    auto *highlighter=static_cast<Highlight*>(syntax);
    highlighter->colors=c;
    QSignalBlocker block(source);
    highlighter->rehighlight();
}
void CellEditor::focusSource() {source->setFocus();}
void CellEditor::copySettings(Object &o) const {
    o.language=language->currentText(); o.label=source->toPlainText(); o.output=output->toPlainText();
    o.shared=shared->isChecked(); o.numbers=numbers->isChecked(); o.collapsed=collapse->isChecked(); o.seconds=seconds;
}
void CellEditor::display(const Object &o) {
    const bool failed=ThemeManager::failed(o.runStatus);
    for(QWidget *widget : {static_cast<QWidget*>(status),static_cast<QWidget*>(output)}) {
        if(widget->property("failed").toBool()!=failed) {
            widget->setProperty("failed",failed);
            widget->style()->unpolish(widget); widget->style()->polish(widget);
        }
    }
    status->setText(o.runStatus+QString(" · %1 ms").arg(o.elapsed));
    status->setToolTip(status->text());
    if(output->toPlainText()!=o.output) output->setPlainText(o.output);
    output->setFixedHeight(qBound(44,(output->blockCount()+1)*output->fontMetrics().lineSpacing()+10,260));
    output->setVisible(!o.collapsed&&!o.output.isEmpty());
    adjustSize();
}
