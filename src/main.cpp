#include "uml.h"
#include "sidebarmenu.h"
#include "conversations.h"
#include "theme.h"
#include "export.h"
#include <QtConcurrent/QtConcurrentRun>

namespace {
const QColor violet("#5965db");
QIcon icon(const QString &name) {
    auto draw=[&](QColor ink) {
        QPixmap map(48,48);
        map.setDevicePixelRatio(2);
        map.fill(Qt::transparent);
        QPainter p(&map);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(ink,1.65,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        auto line=[&](qreal x,qreal y,qreal u,qreal v){p.drawLine(QPointF(x,y),QPointF(u,v));};
        if(name=="cursor") p.drawPolyline(QPolygonF{{6,4},{19,14},{13,15},{10,21},{6,4}});
        else if(name=="text") { line(5,6,19,6); line(12,6,12,19); line(9,19,15,19); }
        else if(name=="arrow" || name=="line") {
            line(5,18,19,5);
            if(name=="arrow"){line(13,5,19,5);line(19,5,19,11);}
        } else if(name=="shapes") {
            p.drawRoundedRect(QRectF(4,4,10,10),2,2);
            p.drawEllipse(QRectF(10,10,10,10));
        } else if(name=="outline") {
            line(4,6,6,6); line(9,6,20,6);
            line(7,12,9,12); line(12,12,20,12);
            line(9,18,11,18); line(14,18,20,18);
        } else if(name=="card") {
            p.drawRoundedRect(QRectF(3,5,18,14),4,4);
            line(7,10,17,10); line(7,14,14,14);
        } else if(name=="image") {
            p.drawRoundedRect(QRectF(3,5,18,14),3,3);
            p.drawEllipse(QRectF(7,8,2,2));
            p.drawPolyline(QPolygonF{{5,17},{11,12},{15,15},{18,11},{21,15}});
        } else if(name=="formula") {
            p.drawPolyline(QPolygonF{{18,5},{6,5},{13,12},{6,19},{18,19}});
        } else if(name=="code") {
            p.drawPolyline(QPolygonF{{8,7},{3,12},{8,17}});
            p.drawPolyline(QPolygonF{{16,7},{21,12},{16,17}});
            line(13,5,11,19);
        } else if(name=="pen" || name=="marker") {
            p.drawPolygon(QPolygonF{{5,15},{16,4},{20,8},{9,19},{4,20}});
            line(12,8,16,12);
            if(name=="marker") line(13,20,20,20);
        } else if(name=="copy") {
            p.drawRoundedRect(QRectF(8,8,12,13),2,2);
            p.drawPolyline(QPolygonF{{6,16},{4,16},{4,4},{16,4},{16,6}});
        } else if(name=="pin") {
            p.drawPolyline(QPolygonF{{10,4},{18,4},{16,7},{16,11},{19,14},{7,14},{10,11},{10,7},{10,4}});
            line(13,14,13,21);
        } else if(name=="more") {
            p.setBrush(ink);
            for(int x : {5,12,19}) p.drawEllipse(QPointF(x,12),.8,.8);
        } else if(name=="undo" || name=="redo") {
            if(name=="redo"){ p.translate(24,0); p.scale(-1,1); }
            QPainterPath path({4,9});
            path.cubicTo(18,3,22,17,14,19);
            p.drawPath(path);
            p.drawPolyline(QPolygonF{{9,4},{4,9},{10,12}});
        } else if(name=="sidebar") {
            p.drawRoundedRect(QRectF(3,5,18,14),2,2); line(9,5,9,19);
        } else if(name=="plus" || name=="minus") {
            line(6,12,18,12); if(name=="plus")line(12,6,12,18);
        } else if(name=="folder") {
            p.drawPolyline(QPolygonF{{3,19},{3,6},{10,6},{12,8},{21,8},{21,19},{3,19}});
        } else {
            p.drawRoundedRect(QRectF(5,3,14,18),2,2); line(8,9,16,9); line(8,13,16,13);
        }
        return map;
    };
    QIcon result;
    result.addPixmap(draw(qApp->palette().window().color().lightness()<128?QColor("#b8c5e0"):QColor("#596a91")),QIcon::Normal,QIcon::Off);
    result.addPixmap(draw(violet),QIcon::Normal,QIcon::On);
    result.addPixmap(draw(QColor("#aab3cd")),QIcon::Disabled);
    return result;
}
DocumentManager example() {
    DocumentManager doc;
    doc.title="Pierwsza notatka";
    auto add=[&](Kind kind,QPointF pos,QSizeF size,QString html,QColor fill=Qt::transparent) {
        Object o; o.kind=kind; o.pos=pos; o.size=size; o.html=html; o.fill=fill; o.z=doc.objects.size();
        fitText(o); doc.objects.append(o); return o.id;
    };
    add(Kind::Text,{78,42},{700,120},
        "<p style='font-size:11pt;color:#5366c9;font-weight:bold'>PRZESTRZEŃ ROBOCZA</p>"
        "<p style='font-size:32pt;font-weight:bold;margin:0'>Pierwsza notatka</p>"
        "<p style='font-size:13pt;color:#596887'>Kliknij dwukrotnie puste miejsce, aby zacząć pisać.</p>");
    const auto center=add(Kind::Rounded,{290,234},{230,94},
        "<p align='center' style='font-size:17pt;font-weight:bold'>Mapa nauki</p>",QColor("#e4e9ff"));
    const auto left=add(Kind::Rounded,{86,417},{235,98},
        "<p align='center' style='font-size:14pt;font-weight:bold'>Zrozum koncepcję</p>"
        "<p align='center' style='color:#586684'>Zapisz ją własnymi słowami.</p>",QColor("#e3f3ed"));
    const auto right=add(Kind::Rounded,{490,417},{237,98},
        "<p align='center' style='font-size:14pt;font-weight:bold'>Sprawdź w praktyce</p>"
        "<p align='center' style='color:#586684'>Dodaj przykład i połącz wnioski.</p>",QColor("#fcf0dd"));
    for(const auto &to : {left,right}) {
        Object o; o.kind=Kind::Arrow; o.from=center; o.to=to; o.fromAnchor={.5,1.}; o.toAnchor={.5,0.}; o.route=2;
        doc.objects.append(o);
    }
    doc.resolve();
    return doc;
}

class Workspace final : public QMainWindow {
public:
    explicit Workspace(QString root):root(std::move(root)),conversations(this->root) {
        for(const auto &suffix : {"notes","backups","exports/pdf"}) QDir(this->root).mkpath(suffix);
        build();
        connect(&timer,&QTimer::timeout,this,[this]{
            canvas->checkpointEdit();
            enqueue();
        });
        timer.setSingleShot(true);
        timer.setInterval(1600);
        connect(canvas,&CanvasManager::changed,this,[this]{
            if(loading) return;
            dirty=true;
            cache[path]=canvas->doc;
            state->setText("Niezapisane");
            timer.start();
            syncControls();
            scheduleOutline();
        });
        connect(canvas,&CanvasManager::editPending,this,[this]{state->setText("Niezapisane");timer.start();scheduleOutline();});
        connect(canvas,&CanvasManager::status,this,[this](const QString &message){state->setText(message);});
        connect(&writer,&QFutureWatcher<bool>::finished,this,[this]{saved();});
        dark=settings.value("dark",false).toBool();
        ThemeManager::apply(*this,dark); canvas->setDark(dark);
        refresh();
        auto last=settings.value("last").toString();
        if(noteTitles.contains(last) && !conversations.noteOptions(last)["trashed"].toBool()) open(last);
        else if(!noteTitles.isEmpty()) {
            QTreeWidgetItemIterator it(tree);
            while(*it && (*it)->data(0,Qt::UserRole).toString().isEmpty()) ++it;
            if(*it) open((*it)->data(0,Qt::UserRole).toString());
            else {canvas->setEnabled(false); title->setEnabled(false);}
        } else create(true);
    }
protected:
    void closeEvent(QCloseEvent *event) override {
        canvas->stopCells();
        if(allowClose) { event->accept(); return; }
        canvas->finishEdit();
        enqueue();
        if(writer.isRunning() || !writingPath.isEmpty() || !queue.isEmpty()) { closing=true; event->ignore(); return; }
        if(!failed.isEmpty()) {
            closing=true;
            for(const auto &name : std::as_const(failed)) if(cache.contains(name)) queue.append({name,cache.value(name)});
            if(!queue.isEmpty()) { pump(); event->ignore(); return; }
        }
        event->accept();
    }
private:
    struct Save { QString path; DocumentManager doc; };
    QString root,path,writingPath;
    ConversationStore conversations;
    ConversationList *threads=nullptr;
    OutlinePanel *outline=nullptr;
    QPushButton *newNote=nullptr;
    QString pendingOutline;
    QTimer outlineTimer;
    QComboBox *section=nullptr;
    QPushButton *folderButton=nullptr,*emptyTrash=nullptr,*undoTrash=nullptr;
    QLabel *notice=nullptr;
    QTimer toastTimer;
    QString undoId;
    QStringList foldersOnDisk;
    QHash<QString,QString> noteTitles;
    QHash<QString,DocumentManager> cache;
    QVector<Save> queue;
    QFutureWatcher<bool> writer;
    QTimer timer;
    QSettings settings;
    CanvasManager *canvas=nullptr;
    QTreeWidget *tree=nullptr;
    QWidget *sidebar=nullptr,*stage=nullptr,*toolbar=nullptr;
    QLabel *state=nullptr;
    QLineEdit *title=nullptr,*search=nullptr;
    QToolButton *grid=nullptr,*snap=nullptr,*magnification=nullptr;
    QHash<int,QToolButton *> tools;
    bool dirty=false,loading=false,dark=false,closing=false,allowClose=false;
    quint64 openRequest=0;
    QString notes() const { return QDir(root).filePath("notes"); }
    QString backups() const { return QDir(root).filePath("backups"); }
    QString notePath(const QString &name) const { return QDir(notes()).filePath(name); }
    QString backupPath(const QString &name) const { return QDir(backups()).filePath(name+".bak"); }
    bool known(const QString &name) const {
        return !name.isEmpty() && (cache.contains(name) || QFile::exists(notePath(name)) ||
            QFile::exists(backupPath(name)) || QFile::exists(backupPath(name)+".recovery"));
    }
    void scheduleLayout() {
        toolbar->adjustSize();
        toolbar->move(qMax(8,(stage->width()-toolbar->width())/2),16);
        toolbar->raise();
    }
    bool eventFilter(QObject *watched,QEvent *event) override {
        if((tree && watched==tree->viewport()) || (threads && watched==threads->viewport())) {
            if(event->type()==QEvent::ContextMenu && static_cast<QContextMenuEvent*>(event)->reason()==QContextMenuEvent::Mouse)
                return true;
            if(event->type()==QEvent::MouseButtonPress || event->type()==QEvent::MouseButtonRelease) {
                auto *mouse=static_cast<QMouseEvent*>(event);
                if(mouse->button()==Qt::RightButton) {
                    if(event->type()==QEvent::MouseButtonRelease) {
                        const auto pos=mouse->position().toPoint();
                        const auto point=mouse->globalPosition().toPoint();
                        if(watched==tree->viewport()) {
                            const auto *item=tree->itemAt(pos);
                            const auto name=item?item->data(0,Qt::UserRole).toString():QString();
                            if(!name.isEmpty()) QTimer::singleShot(0,this,[this,name,point]{sidebarMenu(name,{},point);});
                        } else if(auto *item=threads->itemAt(pos)) {
                            const auto id=item->data(Qt::UserRole).toString();
                            QTimer::singleShot(0,this,[this,id,point]{conversationMenu(id,point);});
                        }
                    }
                    return true;
                }
            }
        }
        if(watched==stage && event->type()==QEvent::Resize) scheduleLayout();
        return QMainWindow::eventFilter(watched,event);
    }
    void build() {
        resize(1360,850); setMinimumSize(780,480);
        setWindowTitle("Margines");
        auto *rootWidget=new QWidget;
        auto *layout=new QHBoxLayout(rootWidget);
        layout->setContentsMargins(0,0,0,0); layout->setSpacing(0);
        setCentralWidget(rootWidget);
        sidebar=new QWidget;
        sidebar->setObjectName("sidebar");
        sidebar->setFixedWidth(244);
        auto *side=new QVBoxLayout(sidebar);
        side->setContentsMargins(17,24,17,15); side->setSpacing(13);
        auto *brand=new QLabel("◈  Margines");
        brand->setObjectName("brand");
        side->addWidget(brand);
        newNote=new QPushButton(icon("plus"),"Nowa notatka");
        newNote->setObjectName("primary");
        side->addWidget(newNote);
        connect(newNote,&QPushButton::clicked,this,[this]{create(false);});
        search=new QLineEdit;
        search->setPlaceholderText("Szukaj notatek…");
        search->setClearButtonEnabled(true);
        side->addWidget(search);
        section=new QComboBox;
        section->addItems({"Biblioteka notatek","Konwersacje","Kosz"});
        section->setAccessibleName("Sekcja panelu bocznego"); side->addWidget(section);
        tree=new QTreeWidget; tree->setHeaderHidden(true); tree->setIndentation(12);
        tree->setColumnCount(2);
        tree->header()->setStretchLastSection(false);
        tree->header()->setSectionResizeMode(0,QHeaderView::Stretch);
        tree->header()->setSectionResizeMode(1,QHeaderView::Fixed);
        tree->setColumnWidth(1,28);
        side->addWidget(tree,1);
        threads=new ConversationList; side->addWidget(threads,1); threads->hide();
        tree->viewport()->installEventFilter(this); threads->viewport()->installEventFilter(this);
        tree->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(tree,&QTreeWidget::customContextMenuRequested,this,[this](QPoint pos){
            auto *item=tree->itemAt(pos);
            if(!item) return;
            const auto name=item->data(0,Qt::UserRole).toString();
            if(!name.isEmpty()) sidebarMenu(name,{},tree->viewport()->mapToGlobal(pos));
        });
        folderButton=new QPushButton(icon("folder"),"Nowy folder"); side->addWidget(folderButton);
        connect(folderButton,&QPushButton::clicked,this,[this]{newFolder();});
        emptyTrash=new QPushButton("Opróżnij kosz konwersacji…"); side->addWidget(emptyTrash); emptyTrash->hide();
        connect(emptyTrash,&QPushButton::clicked,this,[this]{
            QStringList ids;
            const auto rows=conversations.entries();
            for(auto it=rows.begin();it!=rows.end();++it) if(it.value().toObject()["trashed"].toBool()) ids<<it.key();
            if(!ids.isEmpty() && confirmErase(QString("Trwale usunąć wszystkie konwersacje z kosza (%1)?").arg(ids.size())))
                saveConversations(conversations.purge(ids));
        });
        outline=new OutlinePanel(sidebar); outline->hide(); side->addWidget(outline,1);
        outlineTimer.setSingleShot(true);
        connect(&outlineTimer,&QTimer::timeout,this,[this]{updateOutline();});
        connect(outline,&OutlinePanel::back,this,[this]{toggleOutline(false);});
        auto *toast=new QHBoxLayout; side->addLayout(toast);
        notice=new QLabel("Przeniesiono do kosza"); notice->setWordWrap(true);
        undoTrash=new QPushButton("Cofnij"); toast->addWidget(notice,1); toast->addWidget(undoTrash);
        notice->hide(); undoTrash->hide(); toastTimer.setSingleShot(true);
        connect(&toastTimer,&QTimer::timeout,this,[this]{hideNotice();});
        connect(undoTrash,&QPushButton::clicked,this,[this]{restoreConversation(undoId);});
        connect(section,&QComboBox::currentIndexChanged,this,[this](int index){
            tree->setVisible(index==0); folderButton->setVisible(index==0);
            threads->setVisible(index!=0); emptyTrash->setVisible(index==2);
            search->setPlaceholderText(index==0?"Szukaj notatek…":index==1?"Szukaj konwersacji…":"Szukaj w koszu…");
            refreshConversations();
        });
        connect(threads,&ConversationList::menuRequested,this,&Workspace::conversationMenu);
        connect(threads,&QListWidget::itemClicked,this,[this](QListWidgetItem *row){
            if(section->currentIndex()!=1) return;
            const auto note=row->data(Qt::UserRole+1).toString();
            if(noteTitles.contains(note) && note!=path) open(note);
        });
        connect(search,&QLineEdit::textChanged,this,[this]{refresh();});
        connect(tree,&QTreeWidget::itemClicked,this,[this](QTreeWidgetItem *item,int column){
            const auto name=item->data(0,Qt::UserRole).toString();
            if(name.isEmpty()) return;
            if(column==1) {
                if(name==path && !loading) toggleOutline(true);
                else { pendingOutline=name; open(name); }
            } else if(name!=path) {pendingOutline.clear();open(name);}
        });
        layout->addWidget(sidebar);
        auto *main=new QWidget;
        auto *column=new QVBoxLayout(main);
        column->setContentsMargins(0,0,0,0); column->setSpacing(0);
        layout->addWidget(main,1);
        auto *top=new QWidget; top->setObjectName("top");
        auto *topRow=new QHBoxLayout(top);
        topRow->setContentsMargins(14,9,14,9); topRow->setSpacing(7);
        column->addWidget(top);
        stage=new QWidget;
        auto *stageLayout=new QVBoxLayout(stage);
        stageLayout->setContentsMargins(0,0,0,0);
        canvas=new CanvasManager;
        connect(outline,&OutlinePanel::jump,canvas,&CanvasManager::goToHeading);
        connect(outline,&OutlinePanel::rename,this,[this](QString id,QString name){canvas->modifyHeading(id,name);});
        connect(outline,&OutlinePanel::changeLevel,this,[this](QString id,int level){canvas->modifyHeading(id,{},level);});
        connect(outline,&OutlinePanel::hideHeading,canvas,&CanvasManager::hideHeading);
        connect(outline,&OutlinePanel::reorder,canvas,&CanvasManager::moveHeading);
        stageLayout->addWidget(canvas);
        column->addWidget(stage,1);
        auto toolButton=[&](QHBoxLayout *row,QString symbol,QString tip,auto handler){
            auto *button=new QToolButton;
            button->setIcon(icon(symbol)); button->setIconSize({19,19});
            button->setToolTip(tip); button->setAccessibleName(tip);
            button->setFocusPolicy(Qt::NoFocus);
            row->addWidget(button);
            connect(button,&QToolButton::clicked,this,handler);
            return button;
        };
        toolButton(topRow,"sidebar","Pokaż lub ukryj bibliotekę",[this]{toggleSidebar();});
        title=new QLineEdit; title->setObjectName("title"); title->setPlaceholderText("Tytuł notatki");
        topRow->addWidget(title,1);
        connect(title,&QLineEdit::editingFinished,this,[this]{
            const auto value=title->text().trimmed();
            if(value.isEmpty()) { title->setText(canvas->doc.title); return; }
            if(value==canvas->doc.title || loading) return;
            auto before=canvas->doc;
            canvas->doc.title=value;
            canvas->commit(before,"Zmień tytuł");
            refresh();
        });
        auto *undo=toolButton(topRow,"undo","Cofnij",[this]{canvas->finishEdit();canvas->setFocus();canvas->history.undo();});
        auto *redo=toolButton(topRow,"redo","Ponów",[this]{canvas->finishEdit();canvas->setFocus();canvas->history.redo();});
        undo->setEnabled(false); redo->setEnabled(false);
        connect(&canvas->history,&QUndoStack::canUndoChanged,undo,&QToolButton::setEnabled);
        connect(&canvas->history,&QUndoStack::canRedoChanged,redo,&QToolButton::setEnabled);
        state=new QLabel("Gotowe");
        state->setObjectName("subtle");
        topRow->addWidget(state);
        auto *pdf=new QPushButton("Eksportuj PDF");
        topRow->addWidget(pdf);
        connect(pdf,&QPushButton::clicked,this,[this]{exportPdf();});
        toolButton(topRow,"more","Ustawienia",[this]{preferences();});
        toolbar=new QFrame(stage); toolbar->setObjectName("toolbar");
        toolbar->setAttribute(Qt::WA_StyledBackground);
        auto *toolRow=new QHBoxLayout(toolbar);
        toolRow->setContentsMargins(8,5,8,5); toolRow->setSpacing(3);
        const auto addTool=[&](Kind kind,QString symbol,QString key={}){
            auto *button=toolButton(toolRow,symbol,kindName(kind)+(key.isEmpty()?QString():" · "+key),[this,kind]{canvas->choose(kind);canvas->setFocus();});
            button->setCheckable(true); tools[int(kind)]=button;
        };
        addTool(Kind::Select,"cursor","V"); addTool(Kind::Text,"text","T"); addTool(Kind::Arrow,"arrow","A"); addTool(Kind::Line,"line","L");
        auto *shapes=toolButton(toolRow,"shapes","Kształty i bloki",[this]{canvas->setFocus();});
        auto *shapeMenu=new QMenu(shapes); ThemeManager::animateMenu(shapeMenu);
        shapes->setMenu(shapeMenu); shapes->setPopupMode(QToolButton::InstantPopup);
        shapes->setCheckable(true);
        for(auto kind : {Kind::Rectangle,Kind::Rounded,Kind::Ellipse,Kind::Diamond,Kind::Triangle,Kind::Frame,Kind::Callout,Kind::Table,Kind::Code})
            shapeMenu->addAction(kindName(kind),this,[this,kind]{canvas->choose(kind); canvas->setFocus();});
        auto *uml=toolButton(toolRow,"shapes","UML · obiekty i relacje",[this]{canvas->setFocus();});
        uml->setText("UML");uml->setToolButtonStyle(Qt::ToolButtonTextOnly);uml->setCheckable(true);
        auto *umlMenu=new QMenu(uml);
        umlMenu->setToolTipsVisible(true);ThemeManager::animateMenu(umlMenu);
        uml->setMenu(umlMenu);uml->setPopupMode(QToolButton::InstantPopup);
        auto populateUml=[this,umlMenu](bool night){
            umlMenu->clear();
            umlMenu->addSection("Obiekty");
            for(int i=int(Kind::UmlClass);i<=int(Kind::UmlRealization);++i) {
                const auto kind=Kind(i);
                if(kind==Kind::UmlInheritance) umlMenu->addSection("Relacje");
                const auto [local,english]=umlName(kind);
                auto *action=umlMenu->addAction(umlIcon(kind,night),local,this,[this,kind]{canvas->choose(kind);canvas->setFocus();});
                action->setToolTip(local+" · "+english);
            }
        };
        populateUml(dark);
        connect(canvas,&CanvasManager::themeChanged,umlMenu,populateUml);
        addTool(Kind::Image,"image"); addTool(Kind::Formula,"formula"); addTool(Kind::Cell,"code");
        addTool(Kind::Card,"card","B");
        addTool(Kind::Pen,"pen","P"); addTool(Kind::Marker,"marker");
        auto *shadow=new QGraphicsDropShadowEffect(toolbar);
        shadow->setColor(QColor(34,48,93,42)); shadow->setBlurRadius(25); shadow->setOffset(0,5);
        toolbar->setGraphicsEffect(shadow);
        stage->installEventFilter(this);
        connect(canvas,&CanvasManager::toolChanged,this,[this,shapes,uml](Kind kind){
            for(auto it=tools.begin();it!=tools.end();++it) it.value()->setChecked(it.key()==int(kind));
            const bool isUml=umlNode(kind) || umlEdge(kind);
            uml->setChecked(isUml);
            shapes->setChecked(!isUml && !tools.contains(int(kind)));
        });
        tools[int(Kind::Select)]->setChecked(true);
        auto *bottom=new QWidget; bottom->setObjectName("bottom");
        auto *bottomRow=new QHBoxLayout(bottom);
        bottomRow->setContentsMargins(13,3,14,3); bottomRow->setSpacing(3);
        auto *help=new QLabel("Spacja + przeciągnij, aby przesunąć widok");
        help->setObjectName("subtle"); bottomRow->addWidget(help); bottomRow->addStretch();
        auto toggle=[&](QString text,auto fn){
            auto *button=new QToolButton; button->setText(text); button->setCheckable(true);
            button->setFocusPolicy(Qt::NoFocus); bottomRow->addWidget(button);
            connect(button,&QToolButton::clicked,this,fn); return button;
        };
        grid=toggle("Siatka",[this](bool on){auto before=canvas->doc;canvas->doc.grid=on;canvas->commit(before,"Przełącz siatkę");});
        snap=toggle("Przyciąganie",[this](bool on){auto before=canvas->doc;canvas->doc.snap=on;canvas->commit(before,"Przełącz przyciąganie");});
        toolButton(bottomRow,"minus","Oddal",[this]{canvas->zoom(1/1.16);});
        magnification=new QToolButton; magnification->setText("100%"); magnification->setToolTip("Przywróć powiększenie");
        magnification->setFocusPolicy(Qt::NoFocus); bottomRow->addWidget(magnification);
        connect(magnification,&QToolButton::clicked,canvas,&CanvasManager::resetZoom);
        toolButton(bottomRow,"plus","Przybliż",[this]{canvas->zoom(1.16);});
        connect(canvas,&CanvasManager::zoomChanged,this,[this](int value){magnification->setText(QString::number(value)+"%");});
        column->addWidget(bottom);
        auto shortcut=[&](int key,auto action){auto *s=new QShortcut(ShortcutManager::command(key),this);connect(s,&QShortcut::activated,this,action);};
        shortcut(Qt::Key_N,[this]{create(false);});
        shortcut(Qt::Key_S,[this]{canvas->finishEdit();enqueue();});
        shortcut(Qt::Key_E,[this]{exportPdf();});
        QTimer::singleShot(0,this,[this]{scheduleLayout();});
    }
    void toggleSidebar() {
        auto *animation=sidebar->findChild<QPropertyAnimation *>("sidebarAnimation");
        if(animation) return;
        const bool hide=sidebar->isVisible();
        if(!hide) { sidebar->setFixedWidth(0); sidebar->show(); }
        animation=new QPropertyAnimation(sidebar,"maximumWidth",sidebar);
        animation->setObjectName("sidebarAnimation");
        const int start=sidebar->width();
        sidebar->setMinimumWidth(0);
        animation->setStartValue(start); animation->setEndValue(hide?0:244);
        animation->setEasingCurve(QEasingCurve::InOutCubic); animation->setDuration(180);
        connect(animation,&QPropertyAnimation::finished,sidebar,[this,hide]{
            if(hide) sidebar->hide();
            sidebar->setFixedWidth(244);
        });
        animation->start(QAbstractAnimation::DeleteWhenStopped);
    }
    void toggleOutline(bool show) {
        if(show==!outline->isHidden()) {if(show) updateOutline();return;}
        ThemeManager::transition(*sidebar);
        outline->setVisible(show);
        newNote->setVisible(!show); search->setVisible(!show); section->setVisible(!show);
        tree->setVisible(!show && section->currentIndex()==0);
        folderButton->setVisible(!show && section->currentIndex()==0);
        threads->setVisible(!show && section->currentIndex()!=0);
        emptyTrash->setVisible(!show && section->currentIndex()==2);
        if(show) updateOutline();
        else pendingOutline.clear();
    }
    void scheduleOutline() {
        if(!outline->isHidden()) outlineTimer.start(75);
    }
    void updateOutline() {
        if(loading || outline->isHidden() || path.isEmpty()) return;
        outline->showNote("outline/"+path);
        outline->display(canvas->doc.title,canvas->headings(),canvas->doc);
    }
    void syncControls() {
        grid->setChecked(canvas->doc.grid);
        snap->setChecked(canvas->doc.snap);
        if(!title->hasFocus() || title->text().isEmpty()) title->setText(canvas->doc.title);
    }
    void refresh() {
        tree->clear();
        QHash<QString,QTreeWidgetItem *> folders;
        std::function<QTreeWidgetItem *(QString)> folderFor=[&](QString dir)->QTreeWidgetItem *{
            if(dir=="." || dir.isEmpty()) return nullptr;
            if(folders.contains(dir)) return folders[dir];
            const auto leaf=QFileInfo(dir).fileName();
            auto *parent=folderFor(QFileInfo(dir).path());
            auto *item=parent?new QTreeWidgetItem(parent):new QTreeWidgetItem(tree);
            item->setText(0,leaf); item->setIcon(0,icon("folder"));
            item->setData(0,Qt::UserRole+1,dir);
            folders[dir]=item;
            return item;
        };
        const QDir base(notes());
        QDirIterator dirs(notes(),QDir::Dirs|QDir::NoDotAndDotDot|QDir::NoSymLinks,QDirIterator::Subdirectories);
        foldersOnDisk.clear();
        while(dirs.hasNext()) {
            const auto dir=base.relativeFilePath(dirs.next()); foldersOnDisk.append(dir); folderFor(dir);
        }
        foldersOnDisk.sort(Qt::CaseInsensitive);
        QSet<QString> files;
        QDirIterator iterator(notes(),{"*.note"},QDir::Files|QDir::NoSymLinks,QDirIterator::Subdirectories);
        while(iterator.hasNext()) files.insert(base.relativeFilePath(iterator.next()));
        QDirIterator recovery(backups(),{"*.note.bak","*.note.bak.recovery"},QDir::Files|QDir::NoSymLinks,QDirIterator::Subdirectories);
        while(recovery.hasNext()) {
            auto name=QDir(backups()).relativeFilePath(recovery.next());
            name.chop(name.endsWith(".recovery")?13:4);
            files.insert(name);
        }
        for(const auto &name : cache.keys()) files.insert(name);
        QStringList names(files.cbegin(),files.cend());
        names.sort(Qt::CaseInsensitive);
        noteTitles.clear();
        for(const auto &name : names) {
            QString caption=QFileInfo(name).completeBaseName();
            if(cache.contains(name)) caption=cache.value(name).title;
            else {
                const auto indexed=settings.value("titles/"+name).toString();
                if(!indexed.isEmpty()) caption=indexed;
                else if(const auto doc=readNote(notePath(name),backupPath(name)).first) {
                    caption=doc->title; settings.setValue("titles/"+name,caption);
                }
            }
            noteTitles.insert(name,caption);
            const auto options=conversations.noteOptions(name);
            if(options["trashed"].toBool()) continue;
            if(!caption.contains(search->text(),Qt::CaseInsensitive) && !name.contains(search->text(),Qt::CaseInsensitive)) continue;
            const bool pinned=options["pinned"].toBool();
            auto *folder=pinned ? nullptr : folderFor(options["folder"].toString(QFileInfo(name).path()));
            auto *item=folder?new QTreeWidgetItem(folder):new QTreeWidgetItem(tree);
            if(pinned) {
                tree->takeTopLevelItem(tree->indexOfTopLevelItem(item));
                tree->insertTopLevelItem(0,item);
            }
            item->setIcon(0,pinned?icon("pin"):icon("note")); item->setText(0,caption); item->setToolTip(0,caption);
            item->setData(0,Qt::UserRole,name);
            item->setIcon(1,icon("outline"));
            item->setToolTip(1,"Spis nagłówków");
            item->setData(1,Qt::AccessibleTextRole,"Spis nagłówków");
            if(name==path) tree->setCurrentItem(item);
        }
        tree->expandAll();
        if(!conversations.discover(names)) state->setText(conversations.error);
        refreshConversations();
    }
    void refreshConversations() {
        threads->clear();
        const auto rows=conversations.entries();
        bool anyTrashed=false;
        for(auto it=rows.begin();it!=rows.end();++it) {
            const auto row=it.value().toObject();
            const auto note=row["note"].toString();
            const bool trashed=row["trashed"].toBool();
            anyTrashed|=trashed;
            if(trashed!=(section->currentIndex()==2)) continue;
            const auto caption=row["title"].toString(noteTitles.value(note,QFileInfo(note).completeBaseName()));
            if(!caption.contains(search->text(),Qt::CaseInsensitive)) continue;
            const auto folder=row["folder"].toString();
            auto *item=new QListWidgetItem(folder.isEmpty()?caption:folder+"  /  "+caption,threads);
            item->setData(Qt::UserRole+2,row["pinned"].toBool());
            if(row["pinned"].toBool()) item->setIcon(icon("pin"));
            item->setSizeHint({0,34}); item->setData(Qt::UserRole,it.key()); item->setData(Qt::UserRole+1,note);
            item->setToolTip(caption+"\nPowiązana notatka: "+noteTitles.value(note,note));
        }
        if(section->currentIndex()==2) for(auto it=noteTitles.begin();it!=noteTitles.end();++it) {
            if(!conversations.noteOptions(it.key())["trashed"].toBool() || !it.value().contains(search->text(),Qt::CaseInsensitive)) continue;
            auto *item=new QListWidgetItem(icon("note"),"Notatka · "+it.value(),threads);
            item->setData(Qt::UserRole,"note:"+it.key()); item->setData(Qt::UserRole+1,it.key()); item->setSizeHint({0,34});
        }
        threads->sortItems();
        int pinnedCount=0;
        for(int i=0;i<threads->count();++i)
            if(threads->item(i)->data(Qt::UserRole+2).toBool()) threads->insertItem(pinnedCount++,threads->takeItem(i));
        emptyTrash->setEnabled(anyTrashed);
        if(!undoId.isEmpty()) {
            const auto meta=undoId.startsWith("note:")?conversations.noteOptions(undoId.mid(5)):rows[undoId].toObject();
            if(!meta["trashed"].toBool()) hideNotice();
        }
    }
    void hideNotice() { toastTimer.stop(); undoId.clear(); notice->hide(); undoTrash->hide(); }
    bool saveConversations(bool ok) {
        if(!ok) {QMessageBox::warning(this,"Konwersacje",conversations.error); return false;}
        refreshConversations(); return true;
    }
    bool confirmErase(const QString &question) {
        return QMessageBox::question(this,"Kosz",question+"\nPowiązane notatki pozostaną w bibliotece.",
            QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Yes;
    }
    void restoreConversation(QString id) {
        if(id.startsWith("note:")) {
            if(saveConversations(conversations.setOption(id.mid(5),{},"trashed",false))) refresh();
        } else saveConversations(conversations.trash(id,false));
    }
    void conversationMenu(QString id,QPoint point) {
        const auto row=conversations.entries().value(id).toObject();
        if(id.startsWith("note:") || row["trashed"].toBool()) {
            SidebarMenu menu(this);
            auto *restore=menu.action("Przywróć",QStyle::SP_ArrowBack);
            QAction *erase=nullptr;
            if(!id.startsWith("note:")) erase=menu.removeAction("Usuń trwale…");
            const auto selected=menu.exec(point);
            if(selected==restore) restoreConversation(id);
            if(erase && selected==erase && confirmErase("Trwale usunąć wybraną konwersację?"))
                saveConversations(conversations.purge({id}));
        } else if(!row.isEmpty()) sidebarMenu(row["note"].toString(),id,point);
    }
    std::optional<DocumentManager> snapshot(const QString &name) {
        if(!noteTitles.contains(name)) return {};
        if(name==path) { canvas->checkpointEdit(); return canvas->doc; }
        if(cache.contains(name)) return cache.value(name);
        return readNote(notePath(name),backupPath(name)).first;
    }
    static std::pair<std::optional<DocumentManager>,bool> readNote(const QString &original,const QString &backup) {
        for(const auto &candidate : {backup+".recovery",original,backup}) {
            QFile f(candidate);
            if(!f.open(QIODevice::ReadOnly)) continue;
            auto doc=StorageManager::decode(f.readAll());
            if(doc) return {std::move(doc),candidate!=original};
        }
        return {{},false};
    }
    QString libraryFolder(const QString &name) const {
        const auto folder=conversations.noteOptions(name)["folder"].toString(QFileInfo(name).path());
        return folder=="." ? QString() : folder;
    }
    void duplicateNote(const QString &name,const QString &caption,const QString &folder) {
        auto doc=snapshot(name);
        if(!doc) { QMessageBox::warning(this,"Duplikuj","Nie można odczytać treści."); return; }
        doc->title=caption+" (kopia)";
        const auto file="Notatka-"+uid()+".note";
        const auto copy=folder.isEmpty()?file:folder+"/"+file;
        if(!foldersOnDisk.contains(folder) && !folder.isEmpty()) return;
        if(known(copy) || !QDir(backups()).mkpath(folder.isEmpty()?".":folder)
            || !StorageManager::save(notePath(copy),backupPath(copy),*doc)) {
            QMessageBox::warning(this,"Duplikuj","Nie udało się zapisać kopii."); return;
        }
        cache[copy]=*doc; settings.setValue("titles/"+copy,doc->title); refresh();
    }
    void renameNote(const QString &name,const QString &value) {
        auto doc=snapshot(name);
        if(!doc || doc->title==value) return;
        if(name==path) {
            auto before=canvas->doc; canvas->doc.title=value;
            canvas->commit(before,"Zmień nazwę notatki"); title->setText(value); enqueue();
        } else {
            doc->title=value; cache[name]=*doc; settings.setValue("titles/"+name,value);
            bool replaced=false;
            for(auto &entry:queue) if(entry.path==name) {entry.doc=*doc;replaced=true;break;}
            if(!replaced) queue.append({name,*doc});
            pump();
        }
        refresh();
    }
    void sidebarMenu(QString name,QString id,QPoint point) {
        if(!noteTitles.contains(name) || loading) return;
        const bool note=id.isEmpty();
        const auto options=note?conversations.noteOptions(name):conversations.entries()[id].toObject();
        const auto caption=options["title"].toString(noteTitles.value(name));
        const auto folder=options["folder"].toString(libraryFolder(name));
        SidebarMenu menu(this);
        auto *openOutline=note?menu.action("Spis nagłówków",QStyle::SP_FileDialogDetailedView):nullptr;
        auto *rename=menu.action("Zmień nazwę",QStyle::SP_FileDialogDetailedView);
        auto *copy=menu.action("Duplikuj",QStyle::SP_FileIcon);
        auto *pin=menu.action(options["pinned"].toBool()?"Odepnij":"Przypnij",QStyle::SP_ArrowUp);
        rename->setIcon(icon("pen")); copy->setIcon(icon("copy")); pin->setIcon(icon("pin"));
        auto *move=menu.action("Przenieś do folderu",QStyle::SP_DirIcon);
        auto *pdf=note?menu.action("Eksportuj do PDF",QStyle::SP_DialogSaveButton):nullptr;
        auto *reveal=menu.action("Pokaż w menedżerze plików",QStyle::SP_DirOpenIcon);
        auto *trash=menu.removeAction("Usuń");
        auto *chosen=menu.exec(point);
        if(!chosen) return;
        if(chosen==openOutline) {
            if(name==path) toggleOutline(true);
            else {pendingOutline=name;open(name);}
        } else if(chosen==rename) {
            if(note) {
                for(QTreeWidgetItemIterator it(tree);*it;++it) if((*it)->data(0,Qt::UserRole)==name) {
                    renameInSidebar(tree,tree->indexFromItem(*it),caption,[this,name](QString value){renameNote(name,value);}); break;
                }
            } else for(int i=0;i<threads->count();++i) if(threads->item(i)->data(Qt::UserRole)==id) {
                renameInSidebar(threads,threads->model()->index(i,0),caption,[this,id](QString value){
                    saveConversations(conversations.rename(id,value));
                }); break;
            }
        } else if(chosen==copy) duplicateNote(name,caption,folder);
        else if(chosen==pin) {
            if(saveConversations(conversations.setOption(name,id,"pinned",!options["pinned"].toBool()))) refresh();
        } else if(chosen==move) {
            QStringList folders={"Biblioteka (główny katalog)"}; folders+=foldersOnDisk;
            bool ok=false;
            const auto dest=QInputDialog::getItem(this,"Przenieś do folderu","Folder w bibliotece",folders,
                qMax(0,folders.indexOf(folder)),false,&ok);
            if(ok && saveConversations(conversations.setOption(name,id,"folder",dest==folders.first()?QString():dest))) refresh();
        } else if(chosen==pdf) {
            if(auto doc=snapshot(name)) ExportManager::showDialog(this,*doc,QDir(root).filePath("exports/pdf"));
            else QMessageBox::warning(this,"Eksport PDF","Nie można odczytać notatki.");
        } else if(chosen==reveal) {
            const auto original=notePath(name);
            const auto backup=backupPath(name);
            const auto file=QFileInfo::exists(original)?original:(QFileInfo::exists(backup+".recovery")?backup+".recovery":backup);
            if(!QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(file).absolutePath())))
                QMessageBox::warning(this,"Menedżer plików","Nie udało się otworzyć folderu.");
        } else if(chosen==trash && QMessageBox::question(this,"Przenieś do kosza","Przenieść „"+caption+"” do kosza?",
                    QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Yes) {
            if(!conversations.setOption(name,id,"trashed",true)) {saveConversations(false);return;}
            if(!note) threads->animateRemoval(id);
            refresh(); undoId=note?"note:"+name:id; notice->show(); undoTrash->show(); toastTimer.start(8000);
        }
    }
    QString selectedFolder() const {
        auto *item=tree->currentItem();
        if(!item) return {};
        auto dir=item->data(0,Qt::UserRole+1).toString();
        if(dir.isEmpty() && item->parent()) dir=item->parent()->data(0,Qt::UserRole+1).toString();
        return dir;
    }
    void newFolder() {
        bool ok;
        auto name=QInputDialog::getText(this,"Nowy folder","Nazwa",QLineEdit::Normal,{},&ok).trimmed();
        if(!ok || name.isEmpty()) return;
        if(name=="." || name==".." || name.contains(QRegularExpression(R"([/\\:*?"<>|])"))) {
            QMessageBox::warning(this,"Nowy folder","Nazwa zawiera niedozwolone znaki."); return;
        }
        const auto parent=selectedFolder();
        const auto relative=parent.isEmpty()?name:parent+"/"+name;
        if(!QDir(notes()).mkpath(relative)) QMessageBox::warning(this,"Nowy folder","Nie udało się utworzyć folderu.");
        refresh();
    }
    void park() {
        canvas->stopCells(); canvas->finishEdit(); enqueue(); }
    void create(bool demo) {
        park();
        ++openRequest;
        auto doc=demo?example():DocumentManager{};
        const auto folder=selectedFolder();
        const auto filename=(demo?QString("Pierwsza notatka"):QString("Notatka"))+"-"+uid().left(8)+".note";
        assign(folder.isEmpty()?filename:folder+"/"+filename,std::move(doc),true);
        if(!demo) { title->setFocus(); title->selectAll(); }
    }
    void assign(const QString &name,DocumentManager doc,bool needsSave) {
        path=name; title->setEnabled(true);
        loading=true;
        canvas->load(std::move(doc));
        canvas->setEnabled(true);
        canvas->setFocus();
        loading=false;
        title->setText(canvas->doc.title);
        syncControls();
        cache[name]=canvas->doc;
        dirty=needsSave;
        state->setText(needsSave?"Niezapisane":"Zapisano lokalnie");
        settings.setValue("last",name);
        settings.setValue("titles/"+name,canvas->doc.title);
        refresh();
        if(needsSave) enqueue();
        if(pendingOutline==name) {pendingOutline.clear();toggleOutline(true);}
        else if(!outline->isHidden()) updateOutline();
    }
    void open(const QString &name) {
        park();
        const auto request=++openRequest;
        if(cache.contains(name)) { assign(name,cache.value(name),false); return; }
        using Loaded=std::pair<std::optional<DocumentManager>,bool>;
        auto *watcher=new QFutureWatcher<Loaded>(this);
        loading=true;
        canvas->setEnabled(false);
        state->setText("Otwieranie…");
        connect(watcher,&QFutureWatcher<Loaded>::finished,this,[this,watcher,request,name]{
            auto result=watcher->result();
            watcher->deleteLater();
            if(request!=openRequest) return;
            loading=false;
            canvas->setEnabled(true);
            if(!result.first) {
                pendingOutline.clear();
                state->setText("Błąd odczytu");
                QMessageBox::warning(this,"Otwieranie notatki","Plik ani jego kopia nie dają się odczytać.");
                if(path.isEmpty()) create(false);
                else refresh();
                return;
            }
            assign(name,std::move(*result.first),result.second);
            if(result.second) state->setText("Odzyskano notatkę");
        });
        const auto original=notePath(name), backup=backupPath(name);
        watcher->setFuture(QtConcurrent::run([original,backup]() -> Loaded {
            return readNote(original,backup);
        }));
    }
    void enqueue() {
        timer.stop();
        if(path.isEmpty() || !dirty || loading) return;
        cache[path]=canvas->doc;
        settings.setValue("titles/"+path,canvas->doc.title);
        for(auto &entry : queue) if(entry.path==path) {
            entry.doc=canvas->doc; dirty=false; pump(); return;
        }
        queue.append({path,canvas->doc});
        dirty=false;
        pump();
    }
    void pump() {
        if(!writingPath.isEmpty() || queue.isEmpty()) return;
        const auto task=queue.takeFirst();
        writingPath=task.path;
        const auto original=notePath(task.path), backup=backupPath(task.path);
        if(path==task.path) state->setText("Zapisywanie…");
        writer.setFuture(QtConcurrent::run([task,original,backup]{
            if(!QDir().mkpath(QFileInfo(original).absolutePath()) || !QDir().mkpath(QFileInfo(backup).absolutePath())) return false;
            return StorageManager::save(original,backup,task.doc);
        }));
    }
    void saved() {
        const auto name=std::exchange(writingPath,{});
        if(writer.result()) {
            failed.remove(name);
            if(name==path && !dirty) state->setText("Zapisano lokalnie");
        } else {
            failed.insert(name);
            if(name==path) { dirty=true; state->setText("Błąd zapisu"); }
        }
        pump();
        if(closing && writingPath.isEmpty() && queue.isEmpty()) {
            closing=false;
            if(!failed.isEmpty()) {
                QMessageBox::warning(this,"Zapis notatek","Co najmniej jednej notatki nie udało się zapisać. Ponów zapis po sprawdzeniu katalogu danych.");
                return;
            }
            allowClose=true;
            close();
        }
    }
    void exportPdf() {
        if(loading) return;
        canvas->finishEdit();
        ExportManager::showDialog(this,canvas->doc,QDir(root).filePath("exports/pdf"));
    }
    QSet<QString> failed;
    void preferences() {
        QMenu menu(this); ThemeManager::animateMenu(&menu);
        auto *theme=menu.addAction("Ciemny motyw");
        theme->setCheckable(true); theme->setChecked(dark);
        connect(theme,&QAction::toggled,this,[this](bool on){ThemeManager::transition(*this);dark=on;settings.setValue("dark",on);ThemeManager::apply(*this,on);canvas->setDark(on);scheduleLayout();});
        auto *attach=menu.addAction("Zaczepiaj strzałki o obiekty");
        attach->setCheckable(true); attach->setChecked(canvas->tools.attach);
        connect(attach,&QAction::toggled,this,[this](bool on){canvas->tools.attach=on;});
        menu.addAction("Otwórz przykładową notatkę",this,[this]{create(true);});
        menu.exec(QCursor::pos());
    }
};
}

int main(int argc,char **argv) {
    QApplication app(argc,argv);
    app.setApplicationName("Margines");
    app.setOrganizationName("Margines");
    QApplication::setStyle("Fusion");
    QCommandLineParser parser;
    parser.setApplicationDescription("Notatki, mapy myśli i diagramy na swobodnym płótnie.");
    parser.addHelpOption();
    QCommandLineOption storage({"d","data-dir"},"Katalog danych.","katalog",QDir::currentPath());
    parser.addOption(storage);
    parser.process(app);
    const auto directory=QDir(parser.value(storage)).absolutePath();
    if(!QDir().mkpath(directory)) {
        QMessageBox::critical(nullptr,"Margines","Nie udało się utworzyć katalogu danych.");
        return 1;
    }
    QLockFile lock(QDir(directory).filePath(".margines.lock"));
    lock.setStaleLockTime(0);
    if(!lock.tryLock()) {
        QMessageBox::critical(nullptr,"Margines","Katalog danych jest zajęty lub nie można w nim zapisywać.");
        return 1;
    }
    Workspace window(directory);
    window.show();
    return app.exec();
}
