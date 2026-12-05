#include "uml.h"
#include "conversations.h"
#include "theme.h"
#include "export.h"
#include <QtTest>
#include <QProcess>
#include <QSaveFile>
#include <QImageReader>
#include <QImageWriter>

class WorkspaceTest : public QObject {
    Q_OBJECT
private slots:
    void canvas();
    void cards();
    void documentOutline();
    void clipboard();
    void linksAndGroups();
    void imageFormats();
    void studyBlocks();
    void cellDocument();
    void cellThemes();
    void conversationTrash();
    void cellLanguages_data();
    void cellLanguages();
    void cellControl();
    void cellKeyboard();
    void umlDiagrams();
    void storage();
    void pagination();
    void manyObjects();
};

void WorkspaceTest::canvas() {
    CanvasManager view;
    view.resize(900,700);
    view.show();
    view.load({});
    QTest::qWait(30);
    auto click=[&](QPointF p){QTest::mouseClick(view.viewport(),Qt::LeftButton,Qt::NoModifier,view.mapFromScene(p));};
    QTest::mouseDClick(view.viewport(),Qt::LeftButton,Qt::NoModifier,view.mapFromScene({100,180}));
    QVERIFY(view.editing());
    QTest::keyClicks(&view,"freeform text");
    view.checkpointEdit();
    QVERIFY(view.editing());
    QVERIFY(view.doc.objects.first().html.contains("freeform text"));
    QTest::keyClick(&view,Qt::Key_Escape);
    QVERIFY(!view.editing());
    const auto text=view.doc.objects.first();
    view.choose(Kind::Rectangle);
    click({390,170});
    QCOMPARE(view.doc.objects.size(),2);
    const auto node=view.doc.objects.last();
    view.choose(Kind::Arrow);
    click({node.pos.x()+20,node.pos.y()+40});
    QTest::mouseMove(view.viewport(),view.mapFromScene({330,360}));
    click({330,360});
    QCOMPARE(view.doc.objects.size(),3);
    const auto arrow=view.doc.objects.last();
    QCOMPARE(arrow.from,node.id);
    QVERIFY(arrow.end.manhattanLength()>20);
    const auto moveFrom=view.mapFromScene(node.pos+QPointF(90,40));
    const auto moveTo=moveFrom+QPoint(36,67);
    QTest::mousePress(view.viewport(),Qt::LeftButton,Qt::NoModifier,moveFrom);
    QTest::mouseMove(view.viewport(),moveTo,15);
    QTest::mouseRelease(view.viewport(),Qt::LeftButton,Qt::NoModifier,moveTo);
    const auto &doc=std::as_const(view.doc);
    QCOMPARE(doc.find(node.id)->pos,node.pos+QPointF(36,67));
    QCOMPARE(doc.find(arrow.id)->pos,arrow.pos+QPointF(36,67));
    QCOMPARE(doc.find(text.id)->pos,text.pos);
    const auto end=doc.find(arrow.id)->pos+doc.find(arrow.id)->end;
    const auto tip=view.mapFromScene(end);
    view.selected={arrow.id};
    QTest::mousePress(view.viewport(),Qt::LeftButton,Qt::NoModifier,tip);
    QTest::mouseMove(view.viewport(),tip+QPoint(-45,40),15);
    QTest::mouseRelease(view.viewport(),Qt::LeftButton,Qt::NoModifier,tip+QPoint(-45,40));
    QCOMPARE(doc.find(arrow.id)->pos+doc.find(arrow.id)->end,end+QPointF(-45,40));
    view.history.undo();
    QCOMPARE(doc.find(arrow.id)->pos+doc.find(arrow.id)->end,end);
    view.history.undo();
    QCOMPARE(doc.find(node.id)->pos,node.pos);
    view.history.redo();
    QCOMPARE(doc.find(node.id)->pos,node.pos+QPointF(36,67));
    const auto bottom=view.sceneRect().bottom();
    view.verticalScrollBar()->setValue(view.verticalScrollBar()->maximum());
    QVERIFY(view.sceneRect().bottom()>bottom);
    Object distant;
    distant.kind=Kind::Rounded;
    distant.pos={100,12000};
    view.add(distant);
    QVERIFY(view.sceneRect().contains(distant.pos));
}
void WorkspaceTest::clipboard() {
    CanvasManager view;
    QApplication::clipboard()->setText("α\nDrugi wiersz");
    view.paste();
    QCOMPARE(view.doc.objects.size(),1);
    const auto original=view.doc.objects.first();
    QCOMPARE(textDocument(original)->toPlainText(),QString("α\nDrugi wiersz"));
    QImage image(60,30,QImage::Format_RGB32);
    image.fill(Qt::red);
    QApplication::clipboard()->setImage(image);
    view.paste();
    QCOMPARE(view.doc.objects.size(),2);
    QCOMPARE(view.doc.objects.first().pos,original.pos);
    QCOMPARE(view.doc.objects.last().kind,Kind::Image);
    QCOMPARE(view.doc.objects.last().image,image);
    view.selected={original.id,view.doc.objects.last().id};
    view.operate(2);
    view.copy();
    view.paste();
    QCOMPARE(view.doc.objects.size(),4);
    QVERIFY(view.doc.objects[0].group!=view.doc.objects[2].group);
    QCOMPARE(view.doc.objects[2].group,view.doc.objects[3].group);
    view.history.undo();
    QCOMPARE(view.doc.objects.size(),2);
    view.history.redo();
    QCOMPARE(view.doc.objects.size(),4);
}
void WorkspaceTest::linksAndGroups() {
    Object first,second,arrow;
    first.kind=second.kind=Kind::Rounded;
    second.pos={450,150};
    first.group=second.group="group";
    arrow.kind=Kind::Arrow;
    arrow.from=first.id; arrow.to=second.id;
    arrow.fromAnchor={1,.5}; arrow.toAnchor={0,.5};
    DocumentManager doc; doc.objects={first,second,arrow}; doc.resolve();
    QCOMPARE(doc.objects[2].pos,QPointF(260,60));
    QCOMPARE(doc.objects[2].pos+doc.objects[2].end,QPointF(450,210));
    doc.objects[0].angle=90; doc.resolve();
    QCOMPARE(doc.objects[2].pos,QPointF(-60,260));
    const auto clone=SelectionManager::clone(doc.objects,{40,70});
    QCOMPARE(clone[2].from,clone[0].id);
    QCOMPARE(clone[2].to,clone[1].id);
    QCOMPARE(clone[0].group,clone[1].group);
    QVERIFY(clone[0].group!=doc.objects[0].group);
}
void WorkspaceTest::imageFormats() {
    QImage sample(40,20,QImage::Format_RGB32);
    sample.fill(Qt::green);
    for(const auto &format : {"PNG","JPEG","WEBP"}) {
        Object o; o.kind=Kind::Image;
        QBuffer buffer(&o.asset); buffer.open(QIODevice::WriteOnly);
        if(QString(format)=="WEBP" && !QImageWriter::supportedImageFormats().contains("webp")) continue;
        QVERIFY(sample.save(&buffer,format));
        QVERIFY(StorageManager::readImage(o));
        QCOMPARE(o.size,QSizeF(40,20));
    }
#ifndef MARGINES_SVG
    if(!QImageReader::supportedImageFormats().contains("svg")) QSKIP("Brak opcjonalnego dekodera SVG");
#endif
    Object o; o.kind=Kind::Image;
    o.asset="<svg xmlns='http://www.w3.org/2000/svg' width='40' height='20'><rect width='40' height='20' fill='red'/></svg>";
    QVERIFY(StorageManager::readImage(o));
    QCOMPARE(o.size,QSizeF(40,20));
    DocumentManager doc; doc.objects.append(o);
    const auto job=PaginationEngine::plan(doc,{});
    QVERIFY(!ExportManager::preview(job).first().isNull());
}
void WorkspaceTest::studyBlocks() {
    Object equation;
    equation.kind=Kind::Formula;
    equation.label=R"(\frac{a^{2}}{\sqrt{b_{1}}} \leq \infty)";
    const auto math=MathLayout(equation.label).size();
    QVERIFY(math.height()>45);
    fitText(equation);
    QCOMPARE(equation.size.width(),math.width()+16);
    Object code;
    code.kind=Kind::Code;
    code.html=codeHtml("def main():\n    return 0","Python");
    QVERIFY(code.html.contains("color:"));
    QCOMPARE(textDocument(code)->toPlainText(),QString("def main():\n    return 0"));
    Object table;
    table.kind=Kind::Table;
    table.html="<table border='1'><tr><td>A</td><td>B</td></tr></table>";
    fitText(table);
    QVERIFY(table.size.height()>24);
    DocumentManager doc; doc.objects={equation,code,table};
    const auto roundtrip=StorageManager::decode(StorageManager::encode(doc));
    QVERIFY(roundtrip);
    QCOMPARE(roundtrip->objects.first().label,equation.label);
}
void WorkspaceTest::storage() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=directory.filePath("note.note");
    const auto backup=directory.filePath("note.bak");
    DocumentManager document; document.title="Pierwszy zapis";
    Object o; o.kind=Kind::Text; o.html="Treść"; o.pos={3,4}; document.objects.append(o); document.snap=true;
    QVERIFY(StorageManager::save(path,backup,document));
    document.title="Drugi zapis";
    QVERIFY(StorageManager::save(path,backup,document));
    QFile file(path), previous(backup);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QVERIFY(previous.open(QIODevice::ReadOnly));
    const auto decoded=StorageManager::decode(file.readAll());
    const auto old=StorageManager::decode(previous.readAll());
    QVERIFY(decoded.has_value());
    QVERIFY(old.has_value());
    QCOMPARE(decoded->title,document.title);
    QCOMPARE(decoded->objects.first().pos,o.pos);
    QVERIFY(decoded->snap);
    QCOMPARE(old->title,"Pierwszy zapis");
    QVERIFY(!QFile::exists(backup+".recovery"));
    QVERIFY(!StorageManager::decode("{broken"));
    QVERIFY(!StorageManager::save(directory.filePath("missing/note.note"),backup,document));
    QVERIFY(QFile::exists(backup+".recovery"));
}
void WorkspaceTest::pagination() {
    DocumentManager document;
    Object rich;
    rich.fill=Qt::transparent; rich.size={420,40}; rich.html="<p>START_TEST</p>";
    for(int i=0;i<145;++i) rich.html+=QString("<p>wiersz_%1</p>").arg(i,3,10,QChar('0'));
    rich.html+="<p>";
    for(int i=0;i<190;++i) rich.html+=QString("token%1 ").arg(i,3,10,QChar('0'));
    rich.html+="</p><p>KONIEC_TEST</p>";
    fitText(rich);
    document.objects.append(rich);
    Object node,other,link;
    node.kind=other.kind=Kind::Rounded;
    node.pos={0,rich.size.height()+700}; node.size={180,440}; node.html="DIAGRAM_A";
    other.pos=node.pos+QPointF(230,520); other.size={170,300}; other.html="DIAGRAM_B";
    link.kind=Kind::Arrow; link.from=node.id; link.to=other.id;
    document.objects.append({node,other,link});
    const auto before=StorageManager::encode(document);
    const auto plan=PaginationEngine::plan(document,{});
    QVERIFY(plan.pages.size()>3);
    QCOMPARE(StorageManager::encode(document),before);
    const auto diagram=plan.pages.last();
    QVERIFY(diagram.source.contains(node.pos));
    QVERIFY(diagram.source.contains(other.pos+QPointF(other.size.width(),other.size.height())));
    const auto corrected=PaginationEngine::plan(document,{}, {plan.safeBreaks[4]});
    QVERIFY(corrected.pages.first().source.bottom()<plan.pages.first().source.bottom());
    ExportOptions longPage; longPage.continuous=true; longPage.a3=true; longPage.landscape=true;
    QCOMPARE(PaginationEngine::plan(document,longPage).pages.size(),1);
    QTemporaryDir temp;
    const auto pdf=temp.filePath("eksport.pdf");
    QVERIFY(ExportManager::write(pdf,plan));
    QCOMPARE(ExportManager::preview(plan).size(),plan.pages.size());
    if(!QStandardPaths::findExecutable("pdftotext").isEmpty()) {
        QProcess extract;
        extract.start("pdftotext",{pdf,"-"});
        QVERIFY(extract.waitForFinished());
        QCOMPARE(extract.exitCode(),0);
        const auto text=extract.readAllStandardOutput();
        QVERIFY(text.contains("START_TEST"));
        QVERIFY(text.contains("KONIEC_TEST"));
        QVERIFY(text.contains("DIAGRAM_A"));
        QVERIFY(text.contains("DIAGRAM_B"));
        for(int i=0;i<190;++i) {
            const auto token=QString("token%1").arg(i,3,10,QChar('0')).toUtf8();
            QCOMPARE(text.count(token),1);
        }
        for(int i=0;i<145;++i) {
            const auto marker=QString("wiersz_%1").arg(i,3,10,QChar('0')).toUtf8();
            QCOMPARE(text.count(marker),1);
        }
    }
}
void WorkspaceTest::manyObjects() {
    CanvasManager view;
    DocumentManager doc;
    for(int i=0;i<650;++i) {
        Object o; o.kind=Kind::Rounded; o.pos={qreal(i%10*70),qreal(i/10*65)}; o.size={60,50}; doc.objects.append(o);
    }
    QElapsedTimer timer;
    timer.start();
    view.load(doc);
    QCOMPARE(view.doc.objects.size(),650);
    QVERIFY(view.sceneRect().height()>4200);
    QImage frame(850,620,QImage::Format_RGB32);
    QPainter painter(&frame);
    view.resize(frame.size());
    view.render(&painter);
    qInfo()<<"650 objects, scene setup and offscreen render:"<<timer.elapsed()<<"ms";
}
void WorkspaceTest::conversationTrash() {
    QTemporaryDir library;
    QVERIFY(library.isValid());
    QMap<QString,QByteArray> files;
    for(const auto &name : {"notes/example.note","backups/example.note.bak","exports/test.pdf","resources/test.png"}) {
        const auto path=library.filePath(name);
        QVERIFY(QDir().mkpath(QFileInfo(path).path()));
        QFile file(path); QVERIFY(file.open(QIODevice::NewOnly)); files[path]=QByteArray(name); file.write(files[path]);
    }
    ConversationStore store(library.path());
    QVERIFY(store.discover({"example.note"}));
    const auto id=store.entries().keys().first();
    QVERIFY(store.rename(id,"Rozmowa")); QVERIFY(store.discover({"example.note","another.note"}));
    auto other=store.entries().keys(); other.removeAll(id); QCOMPARE(other.size(),1);
    QVERIFY(store.setOption("example.note",{},"folder","Semestr"));
    QVERIFY(store.setOption("example.note",{},"pinned",true));
    QVERIFY(store.setOption("example.note",{},"trashed",true));
    QVERIFY(store.setOption("example.note",id,"pinned",true));
    const ConversationStore saved(library.path());
    QCOMPARE(saved.noteOptions("example.note")["folder"].toString(),"Semestr");
    QVERIFY(saved.noteOptions("example.note")["pinned"].toBool());
    QVERIFY(saved.noteOptions("example.note")["trashed"].toBool());
    QVERIFY(!saved.entries()[id].toObject()["trashed"].toBool());
    QVERIFY(saved.entries()[id].toObject()["pinned"].toBool());
    QVERIFY(!store.purge({id}));
    QVERIFY(store.trash(id,true)); QVERIFY(store.trash(id,false)); QVERIFY(store.trash(id,true));
    QVERIFY(ConversationStore(library.path()).entries()[id].toObject()["trashed"].toBool());
    QVERIFY(!store.purge({id,other.first()})); QCOMPARE(store.entries().size(),2);
    QVERIFY(store.trash(other.first(),true)); QVERIFY(store.purge({id,other.first()}));
    ConversationStore reopened(library.path());
    QVERIFY(reopened.discover({"example.note","another.note"})); QVERIFY(reopened.entries().isEmpty());
    for(auto it=files.begin();it!=files.end();++it) {
        QFile file(it.key()); QVERIFY(file.open(QIODevice::ReadOnly)); QCOMPARE(file.readAll(),it.value());
    }
}
void WorkspaceTest::cellThemes() {
    Object o; o.kind=Kind::Cell; o.language="Python"; o.label="print(42)"; o.output="Error"; o.runStatus="Kod zakończenia 1";
    CanvasManager view; view.add(o,true);
    auto *cell=view.scene()->items().first();
    auto *proxy=dynamic_cast<QGraphicsProxyWidget*>(cell); QVERIFY(proxy);
    auto *edit=proxy->widget()->findChild<QPlainTextEdit*>(); QVERIFY(edit);
    const auto bytes=StorageManager::encode(view.doc);
    QSignalSpy changed(&view,&CanvasManager::changed);
    for(const bool dark : {true,false,true}) {
        view.setDark(dark);
        const auto colors=ThemeManager::cell(dark);
        QCOMPARE(view.item(o.id)->darkPaper,dark);
        const auto ranges=edit->document()->begin().layout()->formats();
        QVERIFY(!ranges.isEmpty()); QCOMPARE(ranges.first().format.foreground().color(),QColor(colors.keyword));
        const auto html=textDocument(o,dark)->toHtml();
        QVERIFY(html.contains(colors.keyword)); QVERIFY(html.contains(colors.error)); QVERIFY(html.contains(colors.muted));
        QCOMPARE(StorageManager::encode(view.doc),bytes);
    }
    QCOMPARE(changed.count(),0);
}

void WorkspaceTest::cellDocument() {
    QTemporaryDir tmp;
    DocumentManager doc;
    Object o; o.kind=Kind::Cell; o.language="Python"; o.label="print(123)"; o.output="saved output";
    o.runStatus="Kod zakończenia 0"; o.elapsed=53; o.pos={120,75}; o.shared=true; o.collapsed=true;
    o.seconds=17; o.size.setWidth(490); fitText(o); doc.objects={o};
    QVERIFY(StorageManager::save(tmp.filePath("test.note"),tmp.filePath("test.bak"),doc));
    QFile file(tmp.filePath("test.note")); QVERIFY(file.open(QIODevice::ReadOnly));
    auto loaded=StorageManager::decode(file.readAll()); QVERIFY(loaded);
    QCOMPARE(StorageManager::encode(*loaded),StorageManager::encode(doc));
    const auto plan=PaginationEngine::plan(*loaded,{});
    QVERIFY(!plan.document.objects.first().collapsed);
    auto pdf=tmp.filePath("cell.pdf");
    QVERIFY(ExportManager::write(pdf,plan));
    QProcess extract; extract.start("pdftotext",{pdf,"-"}); QVERIFY(extract.waitForFinished());
    const auto text=extract.readAllStandardOutput();
    QVERIFY(text.contains("Python")); QVERIFY(text.contains("print(123)")); QVERIFY(text.contains("saved output"));
    for(int i=0;i<180;++i) o.label+="\nprint("+QString::number(i)+")";
    fitText(o); doc.objects={o};
    const auto large=PaginationEngine::plan(doc,{}); QVERIFY(large.pages.size()>1);
    QVERIFY(ExportManager::write(pdf,large));
    extract.start("pdftotext",{pdf,"-"}); QVERIFY(extract.waitForFinished());
    auto pages=extract.readAllStandardOutput();
    for(int i=0;i<180;++i) QVERIFY(pages.contains(QString("print(%1)").arg(i).toUtf8()));
}

void WorkspaceTest::cellLanguages_data() {
    QTest::addColumn<QString>("language"); QTest::addColumn<QString>("code");
    QTest::newRow("Python")<<"Python"<<"print(42)";
    QTest::newRow("C")<<"C"<<"#include <stdio.h>\nint main(){puts(\"42\");}";
    QTest::newRow("C++")<<"C++"<<"#include <iostream>\nint main(){std::cout << 42;}";
    QTest::newRow("Bash")<<"Bash"<<"echo 42";
    QTest::newRow("JavaScript")<<"JavaScript"<<"console.log(42)";
    QTest::newRow("Java")<<"Java"<<"class Main {public static void main(String[] args){System.out.println(42);}}";
    QTest::newRow("Rust")<<"Rust"<<"fn main(){println!(\"42\");}";
}
void WorkspaceTest::cellLanguages() {
    QFETCH(QString,language); QFETCH(QString,code);
    CellRunner runner; QSignalSpy results(&runner,&CellRunner::result);
    runner.run("sample",language,code,false,15);
    QTRY_COMPARE_WITH_TIMEOUT(results.count(),1,18000);
    auto row=results.first();
    if(row[1].toString().contains("Brak narzędzia:")) {
        QCOMPARE(row[2].toString(),"Kod zakończenia 127");
        QSKIP(qPrintable(row[1].toString()));
    }
    QVERIFY2(row[2].toString()=="Kod zakończenia 0",qPrintable(row[2].toString()+" "+row[1].toString()));
    QCOMPARE(row[1].toString().trimmed(),"42");
}
void WorkspaceTest::cellControl() {
    CellRunner runner; QSignalSpy results(&runner,&CellRunner::result);
    auto run=[&](QString lang,QString code,bool shared=false,int seconds=10){
        results.clear(); runner.run("one",lang,code,shared,seconds);
    };
    run("C","int main( {");
    QTRY_COMPARE_WITH_TIMEOUT(results.size(),1,12000);
    QVERIFY(results.first()[1].toString().contains("Błąd kompilacji"));
    run("Python","answer=42",true);
    QTRY_COMPARE_WITH_TIMEOUT(results.size(),1,12000);
    run("Python","print(answer)",true);
    QTRY_COMPARE_WITH_TIMEOUT(results.size(),1,12000);
    QCOMPARE(results.first()[1].toString().trimmed(),"42");
    runner.stop();
    run("Python","print(answer)",true);
    QTRY_COMPARE_WITH_TIMEOUT(results.size(),1,12000);
    QVERIFY(results.first()[1].toString().contains("NameError"));
    run("Python","while True: pass",false,1);
    QTRY_COMPARE_WITH_TIMEOUT(results.size(),1,3000);
    QCOMPARE(results.first()[2].toString(),"Przekroczono limit czasu");
    run("Bash","sleep 60"); QTest::qWait(100); runner.stop();
    QCOMPARE(results.size(),1); QCOMPARE(results.first()[2].toString(),"Zatrzymano");
    run("Python","answer=73",true);
    QTRY_COMPARE_WITH_TIMEOUT(results.size(),1,5000);
    QSignalSpy stream(&runner,&CellRunner::progress);
    run("Python","import time\nprint('ready',flush=True)\ntime.sleep(20)",true);
    QTRY_VERIFY_WITH_TIMEOUT(!stream.isEmpty(),5000);
    runner.reset("one");
    QTRY_VERIFY_WITH_TIMEOUT(!runner.busy(),5000);
    QVERIFY(results.isEmpty());
    run("Python","print(answer)",true);
    QTRY_COMPARE_WITH_TIMEOUT(results.size(),1,5000);
    QCOMPARE(results.first()[1].toString().trimmed(),"73");
    QTemporaryDir tmp; QFile sentinel(tmp.filePath("private")); QVERIFY(sentinel.open(QIODevice::WriteOnly)); sentinel.close();
    run("Python","import os; print(os.path.exists('"+sentinel.fileName()+"'))");
    QTRY_COMPARE_WITH_TIMEOUT(results.size(),1,12000);
    QCOMPARE(results.first()[1].toString().trimmed(),"False");
}
void WorkspaceTest::cellKeyboard() {
    CanvasManager view; view.resize(900,700); view.show(); view.load({});
    Object o; o.kind=Kind::Cell; o.language="Python"; o.label="print(42)"; o.size.setWidth(540);
    view.add(o,true);
    auto *proxy=qgraphicsitem_cast<QGraphicsProxyWidget*>(view.scene()->focusItem());
    QVERIFY(proxy);
    auto *source=proxy->widget()->findChild<QPlainTextEdit*>(); QVERIFY(source);
    QTest::keyClick(source,Qt::Key_Tab);
    QVERIFY(view.doc.objects.first().label.startsWith("    "));
    QTest::keyClick(source,Qt::Key_Backtab,Qt::ShiftModifier);
    QCOMPARE(view.doc.objects.first().label,"print(42)");
    auto *reset=proxy->widget()->findChild<QToolButton*>();
    for(auto *button:proxy->widget()->findChildren<QToolButton*>()) if(button->accessibleName().startsWith("Reset Cell")) reset=button;
    QVERIFY(reset && reset->accessibleName().startsWith("Reset Cell"));
    const auto initial=view.doc.objects.first();
    reset->click();
    QCOMPARE(view.doc.objects.first().label,"print(42)");
    QCOMPARE(view.doc.objects.first().runStatus,"Gotowa");
    const auto cursor=source->textCursor().position();
    const auto selection=view.selected;
    const auto origin=view.mapToScene(view.viewport()->rect().center());
    for(const auto modifier:{Qt::ControlModifier,Qt::ShiftModifier,Qt::ShiftModifier,Qt::ControlModifier}) {
        QTest::keyClick(source,Qt::Key_Return,modifier);
        QTRY_COMPARE_WITH_TIMEOUT(view.doc.objects.first().output.trimmed(),"42",5000);
        QCOMPARE(view.doc.objects.size(),1);
        QCOMPARE(source->textCursor().position(),cursor);
        QCOMPARE(view.selected,selection);
        QCOMPARE(view.mapToScene(view.viewport()->rect().center()),origin);
    }
    reset->click();
    QCOMPARE(view.doc.objects.first().output,QString());
    QCOMPARE(view.doc.objects.first().elapsed,0);
    QCOMPARE(view.doc.objects.first().label,initial.label);
    QCOMPARE(view.doc.objects.first().size,initial.size);
    auto *lang=proxy->widget()->findChild<QComboBox*>();
    lang->setCurrentText("C");
    source->setPlainText("int main( {");
    QTest::keyClick(source,Qt::Key_Return,Qt::ShiftModifier);
    QTRY_VERIFY_WITH_TIMEOUT(view.doc.objects.first().output.contains("Błąd kompilacji"),5000);
    reset->click();
    QCOMPARE(view.doc.objects.first().language,"C");
    QVERIFY(view.doc.objects.first().output.isEmpty());
    QCOMPARE(view.doc.objects.first().label,"int main( {");
    lang->setCurrentText("Python");
    source->setPlainText("import time\nprint('started', flush=True)\ntime.sleep(20)");
    QTest::keyClick(source,Qt::Key_Return,Qt::ShiftModifier);
    QTRY_COMPARE_WITH_TIMEOUT(view.doc.objects.first().runStatus,"W toku",5000);
    QTRY_VERIFY_WITH_TIMEOUT(proxy->widget()->findChildren<QPlainTextEdit*>().last()->toPlainText().contains("started"),5000);
    reset->click();
    QCOMPARE(view.doc.objects.first().runStatus,"Gotowa");
    QVERIFY(view.doc.objects.first().output.isEmpty());
    QCOMPARE(view.doc.objects.first().label,source->toPlainText());
    QCOMPARE(view.doc.objects.size(),1);
    view.finishEdit();
}

void WorkspaceTest::cards() {
    CanvasManager view;
    view.resize(900,700);
    view.show(); view.load({});
    QTest::qWait(30);
    Object text; text.html="Treść"; text.pos={140,140};
    view.add(text);
    QTest::keyClick(&view,Qt::Key_B);
    QCOMPARE(view.tools.active,Kind::Card);
    auto point=[&](QPointF p){return view.mapFromScene(p);};
    QTest::mousePress(view.viewport(),Qt::LeftButton,Qt::NoModifier,point({100,100}));
    QTest::mouseMove(view.viewport(),point({460,250}),20);
    QVERIFY(view.tools.draft);
    QCOMPARE(view.tools.draft->size,QSizeF(360,150));
    QCOMPARE(view.doc.objects.size(),1);
    QTest::mouseRelease(view.viewport(),Qt::LeftButton,Qt::NoModifier,point({460,250}));
    QCOMPARE(view.doc.objects.size(),2);
    const auto id=view.doc.objects.last().id;
    QVERIFY(view.item(id)->zValue()<view.item(text.id)->zValue());

    QTest::mousePress(view.viewport(),Qt::LeftButton,Qt::NoModifier,point({100,100}));
    QTest::mouseMove(view.viewport(),point({80,85}),20);
    QCOMPARE(view.item(id)->data.size,QSizeF(380,165));
    QTest::mouseRelease(view.viewport(),Qt::LeftButton,Qt::NoModifier,point({80,85}));
    view.history.undo(); QCOMPARE(view.item(id)->data.size,QSizeF(360,150));
    view.history.redo(); QCOMPARE(view.item(id)->data.size,QSizeF(380,165));

    view.stepLayer(true); QVERIFY(view.item(id)->zValue()>view.item(text.id)->zValue());
    view.history.undo(); QVERIFY(view.item(id)->zValue()<view.item(text.id)->zValue());
    view.history.redo(); view.stepLayer(false);
    QVERIFY(view.item(id)->zValue()<view.item(text.id)->zValue());

    view.selected={text.id};
    view.surroundSelection(36);
    const auto around=view.doc.objects.last().id;
    QVERIFY(view.item(around)->sceneBoundingRect().contains(view.item(text.id)->sceneBoundingRect()));
    QVERIFY(view.item(around)->zValue()<view.item(text.id)->zValue());
    view.history.undo(); QVERIFY(!view.item(around));
    view.history.redo(); QVERIFY(view.item(around));

    QSet<QRgb> fills;
    auto sample=[&] {
        QImage image(120,100,QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        view.item(id)->render(painter);
        painter.end();
        return image.pixelColor(70,50);
    };
    for(int preset=0;preset<5;++preset) for(bool dark:{false,true}) {
        auto updated=view.doc;
        updated.find(id)->card.preset=preset;
        view.apply(updated); view.setDark(dark);
        fills.insert(sample().rgba());
    }
    QCOMPARE(fills.size(),10);

    view.selected={id};
    const auto before=StorageManager::encode(view.doc);
    const auto color=sample();
    QTimer::singleShot(0,this,[&]{
        auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if(!dialog) return;
        auto *preset=dialog->findChild<QComboBox*>();
        auto *slider=dialog->findChildren<QSlider*>().first();
        preset->setCurrentIndex(1); slider->setValue(30);
        const auto live=sample();
        const auto width=view.item(id)->data.width;
        const auto bytes=StorageManager::encode(view.doc);
        dialog->reject();
        QVERIFY(live!=color); QCOMPARE(width,3.); QCOMPARE(bytes,before);
    });
    view.properties();
    QCOMPARE(sample(),color);
    QCOMPARE(StorageManager::encode(view.doc),before);

    const QColor custom("#39506a");
    QTimer::singleShot(0,this,[&]{
        auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if(!dialog) return;
        dialog->findChild<QComboBox*>()->setCurrentIndex(3);
        dialog->findChild<QSlider*>("")->setValue(24);
        for(auto *button:dialog->findChildren<QPushButton*>()) if(button->text()=="#3d3426") {
            QTimer::singleShot(0,this,[&]{
                auto *picker=qobject_cast<QColorDialog*>(QApplication::activeModalWidget());
                if(!picker) return;
                picker->setCurrentColor(custom);
                const auto shown=sample();
                picker->accept();
                QCOMPARE(shown,custom);
            });
            button->click();
            break;
        }
        for(auto *box:dialog->findChildren<QCheckBox*>())
            if(box->text().startsWith("Powiąż")) box->setChecked(true);
        dialog->accept();
    });
    view.properties();
    QCOMPARE(view.item(id)->data.card.preset,3);
    QCOMPARE(view.item(id)->data.card.fill,custom);
    QVERIFY(view.item(id)->data.card.members.contains(text.id));
    view.history.undo(); QCOMPARE(view.item(id)->data.card.preset,4);
    view.history.redo(); QCOMPARE(view.item(id)->data.card.preset,3);
    const auto originalPos=view.item(text.id)->pos();
    const auto cardPos=view.item(id)->pos();
    QTest::mousePress(view.viewport(),Qt::LeftButton,Qt::NoModifier,point({90,110}));
    QTest::mouseMove(view.viewport(),point({120,145}),20);
    QTest::mouseRelease(view.viewport(),Qt::LeftButton,Qt::NoModifier,point({120,145}));
    QVERIFY(view.item(text.id)->pos()!=originalPos);
    QCOMPARE(view.item(text.id)->pos()-originalPos,view.item(id)->pos()-cardPos);

    QTemporaryDir directory;
    const auto filePath=directory.filePath("cards.note");
    QVERIFY(StorageManager::save(filePath,directory.filePath("backup"),view.doc));
    QFile file(filePath); QVERIFY(file.open(QIODevice::ReadOnly));
    auto restored=StorageManager::decode(file.readAll());
    QVERIFY(restored);
    QCOMPARE(StorageManager::encode(*restored),StorageManager::encode(view.doc));
    view.load(*restored);
    QCOMPARE(view.item(id)->data.card.preset,3);
}

void WorkspaceTest::documentOutline() {
    CanvasManager view; view.resize(900,650); view.show();
    DocumentManager doc;
    Object left; left.pos={-500,120}; left.html="<h1>Wspólny tytuł</h1><h2>Podtemat</h2><h3>Szczegół</h3><p><b>Pogrubienie</b></p>";
    Object right; right.pos={1700,800}; right.html="<h1>Wspólny tytuł</h1>";
    fitText(left); fitText(right); doc.objects={left,right}; view.load(doc);
    auto headings=view.headings(); QCOMPARE(headings.size(),4);
    QVERIFY(headings[0].id!=headings[3].id);
    QVERIFY(!QUuid(headings[1].id).isNull());
    QCOMPARE(headings[2].level,3);
    const auto main=headings[0].id, child=headings[1].id, detail=headings[2].id, far=headings[3].id;
    view.moveHeading(main,far,true);
    QCOMPARE(view.doc.outlineOrder,(QStringList{far,main,child,detail}));
    QCOMPARE(view.doc.find(left.id)->pos,left.pos);
    view.history.undo(); QVERIFY(view.doc.outlineOrder.isEmpty());
    view.history.redo();
    view.modifyHeading(child,"Nowa nazwa");
    QCOMPARE(view.headings()[1].text,"Nowa nazwa");
    QCOMPARE(view.headings()[1].id,child);
    view.modifyHeading(child,{},3);
    QCOMPARE(view.headings()[1].level,3);
    QCOMPARE(view.headings()[1].id,child);
    view.hideHeading(detail);
    QVERIFY(view.doc.hiddenHeadings.contains(detail));
    QCOMPARE(view.headings().size(),4);
    view.history.undo();
    QVERIFY(!view.doc.hiddenHeadings.contains(detail));

    view.zoom(1.25);
    const auto zoom=view.transform();
    view.goToHeading(far);
    QTest::qWait(400);
    QVERIFY(view.viewport()->rect().contains(view.mapFromScene(view.headings().last().sceneRect.topLeft())));
    const auto oldCenter=view.mapToScene(view.viewport()->rect().center());
    auto moved=view.doc;
    moved.find(right.id)->pos={-1450,-900};
    view.apply(moved);
    view.goToHeading(far);
    QTest::qWait(400);
    const auto center=view.mapToScene(view.viewport()->rect().center());
    QVERIFY(center.x()<oldCenter.x()-1000 && center.y()<oldCenter.y()-1000);
    QVERIFY(view.viewport()->rect().contains(view.mapFromScene(view.headings().last().sceneRect.topLeft())));
    QCOMPARE(view.transform(),zoom);
    QTemporaryDir library;
    const auto filePath=library.filePath("outline.note");
    QVERIFY(StorageManager::save(filePath,library.filePath("backup"),view.doc));
    QFile file(filePath); QVERIFY(file.open(QIODevice::ReadOnly));
    const auto restored=StorageManager::decode(file.readAll()); QVERIFY(restored);
    view.load(*restored);
    QCOMPARE(view.doc.outlineOrder,(QStringList{far,main,child,detail}));
    QCOMPARE(view.headings()[1].id,child);

    OutlinePanel panel; panel.show();
    panel.display("Próba",view.headings(),view.doc);
    auto *tree=panel.findChild<QTreeWidget*>();
    QCOMPARE(tree->topLevelItemCount(),2);
    QCOMPARE(tree->topLevelItem(0)->data(0,Qt::UserRole).toString(),far);
    const auto *parent=tree->topLevelItem(1);
    QVERIFY(parent->isExpanded());
    QCOMPARE(parent->child(0)->text(0),"Nowa nazwa");
    tree->collapseAll(); QVERIFY(!parent->isExpanded());
    tree->expandAll(); QVERIFY(parent->isExpanded());
    panel.findChild<QLineEdit*>()->setText("Nowa nazwa");
    QCOMPARE(tree->topLevelItemCount(),1);
    for(const bool dark:{true,false}) {
        ThemeManager::apply(panel,dark);view.setDark(dark);
        QVERIFY(panel.isVisible());
    }
}

void WorkspaceTest::umlDiagrams() {
    CanvasManager view;
    view.resize(1050,760);view.show();view.load({});
    QTest::qWait(35);
    Object first,second,block;
    for(auto *o:{&first,&second,&block}) {o->kind=Kind::UmlClass;setupUml(*o);}
    first.pos={100,180};second.pos={660,180};block.pos={385,154};
    first.uml.name="Person"; first.uml.attributes="- name: str<br>- age: int";
    second.uml.name="Student"; block.uml.name="Przeszkoda";
    view.add(first);view.add(second);view.add(block);
    const auto left=view.item(first.id)->data;
    const auto right=view.item(second.id)->data;
    const QPointF a=left.pos+QPointF(left.size.width(),left.size.height()/2);
    const QPointF b=right.pos+QPointF(0,right.size.height()/2);
    view.choose(Kind::UmlInheritance);
    QTest::mousePress(view.viewport(),Qt::LeftButton,Qt::NoModifier,view.mapFromScene(a));
    QTest::mouseMove(view.viewport(),view.mapFromScene(b),25);
    QVERIFY(view.tools.draft && view.tools.draft->routed.size()>2);
    QTest::mouseRelease(view.viewport(),Qt::LeftButton,Qt::NoModifier,view.mapFromScene(b));
    QCOMPARE(view.doc.objects.size(),4);
    const auto id=view.doc.objects.last().id;
    const auto *edge=view.doc.find(id);
    QCOMPARE(edge->from,first.id);QCOMPARE(edge->to,second.id);
    QVERIFY(QLineF(edge->pos,a).length()<2);
    QVERIFY(QLineF(edge->pos+edge->end,b).length()<2);
    const auto path=view.item(id)->outline().translated(view.item(id)->pos());
    const auto obstacle=view.item(block.id)->data.box().translated(block.pos).adjusted(1,1,-1,-1);
    for(int i=1;i<200;++i) QVERIFY(!obstacle.contains(path.pointAtPercent(i/200.)));

    // Move a class through its normal canvas gesture, observing the edge before mouse release.
    view.selected={first.id};
    const auto at=left.pos+QPointF(32,32), moved=at+QPointF(-35,58);
    QTest::mousePress(view.viewport(),Qt::LeftButton,Qt::NoModifier,view.mapFromScene(at));
    QTest::mouseMove(view.viewport(),view.mapFromScene(moved),25);
    const auto movedNode=view.item(first.id)->data;
    QVERIFY(movedNode.pos!=left.pos);
    QVERIFY(QLineF(view.item(id)->pos(),movedNode.pos+umlAnchorPoint(movedNode,view.item(id)->data.fromAnchor)).length()<1);
    QTest::mouseRelease(view.viewport(),Qt::LeftButton,Qt::NoModifier,view.mapFromScene(moved));
    view.history.undo(); QCOMPARE(view.item(first.id)->pos(),left.pos);
    view.history.redo(); QCOMPARE(view.item(first.id)->pos(),movedNode.pos);

    view.selected={first.id};const auto corner=movedNode.pos+QPointF(movedNode.size.width(),movedNode.size.height());
    QTest::mousePress(view.viewport(),Qt::LeftButton,Qt::NoModifier,view.mapFromScene(corner));
    QTest::mouseMove(view.viewport(),view.mapFromScene(corner+QPointF(35,0)),25);
    QVERIFY(view.item(first.id)->data.size.width()>movedNode.size.width());
    QVERIFY(view.item(id)->pos().x()>movedNode.pos.x()+movedNode.size.width());
    QTest::mouseRelease(view.viewport(),Qt::LeftButton,Qt::NoModifier,view.mapFromScene(corner+QPointF(35,0)));
    const auto wide=view.item(first.id)->data;
    QTimer::singleShot(0,this,[&]{
        auto *panel=qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if(!panel) return;
        auto *edit=panel->findChild<QTabWidget*>();
        auto *attributes=qobject_cast<QTextEdit*>(edit->widget(1));
        attributes->setPlainText("- name: str\n- age: int\n- address: str\n- town: str\n- email: str");
        const auto visualHeight=view.item(first.id)->data.size.height();
        const auto savedHeight=std::as_const(view.doc).find(first.id)->size.height();
        const auto edgePosition=view.item(id)->pos();
        panel->accept();
        QVERIFY(visualHeight>savedHeight);
        QVERIFY(edgePosition.y()>wide.pos.y()+wide.size.height()/2);
    });
    view.properties();
    QVERIFY(view.item(first.id)->data.size.height()>wide.size.height());
    view.history.undo(); QCOMPARE(view.item(first.id)->data.size,wide.size);
    view.history.redo();

    auto manual=view.doc;
    auto *r=manual.find(id);
    r->uml.manual=true;r->uml.waypoints={{365,95},{590,95}};
    r->label="uczy się";r->uml.startMultiplicity="1";r->uml.endMultiplicity="0..*"; r->uml.endRole="student";
    view.apply(manual);
    view.selected={id};
    const auto waypoint=r->uml.waypoints.first();
    QTest::mousePress(view.viewport(),Qt::LeftButton,Qt::NoModifier,view.mapFromScene(waypoint));
    QTest::mouseMove(view.viewport(),view.mapFromScene(waypoint+QPointF(10,-22)),25);
    const auto revised=view.item(id)->data.uml.waypoints;
    QVERIFY(revised.first()!=waypoint);
    QTest::mouseRelease(view.viewport(),Qt::LeftButton,Qt::NoModifier,view.mapFromScene(waypoint+QPointF(10,-22)));
    auto document=view.doc;
    document.find(first.id)->pos+=QPointF(0,40);
    document.resolve();
    QCOMPARE(document.find(id)->uml.waypoints,revised);
    view.selected={first.id,second.id};
    view.operate(1);
    QCOMPARE(view.doc.objects.size(),7);
    const auto &cloned=view.doc.objects.last();
    QVERIFY(umlEdge(cloned.kind));QVERIFY(cloned.from!=first.id && cloned.to!=second.id);
    QVERIFY(!cloned.from.isEmpty() && !cloned.to.isEmpty());

    for(int k=int(Kind::UmlClass);k<=int(Kind::UmlRealization);++k) {
        Object symbol;symbol.kind=Kind(k);setupUml(symbol);symbol.end={105,45};
        symbol.pos={40.,k*180.};
        if(umlNode(symbol.kind)) {
            symbol.uml.name="UmlPrzyklad"; symbol.uml.attributes="- name: str";symbol.uml.methods="+ describe()";
            fitUml(symbol);
        }
        QVERIFY(!umlIcon(symbol.kind,false).isNull());
        std::unique_ptr<CanvasObject> item(makeItem(symbol));
        QSet<QRgb> backgrounds;
        for(int style=0;style<5;++style) for(bool dark:{false,true}) {
            symbol.uml.style=style; item->updateObject(symbol); item->setDarkPaper(dark);
            QImage target(270,240,QImage::Format_ARGB32_Premultiplied);target.fill(Qt::transparent);
            QPainter painter(&target);painter.translate(24,30);item->render(painter);painter.end();
            QVERIFY(!item->outline().isEmpty());
            if(umlNode(symbol.kind)) backgrounds.insert(target.pixel(60,40));
        }
        if(umlNode(symbol.kind)) QCOMPARE(backgrounds.size(),10);
        document.objects.append(symbol);
    }
    const auto roundtrip=StorageManager::decode(StorageManager::encode(document));
    QVERIFY(roundtrip); QCOMPARE(roundtrip->objects.size(),document.objects.size());
    const auto *restored=roundtrip->find(id);
    QCOMPARE(restored->uml.waypoints,revised);
    QCOMPARE(restored->uml.endMultiplicity,"0..*");
    QCOMPARE(restored->from,first.id);
    QTemporaryDir tmp;
    const auto job=PaginationEngine::plan(*roundtrip,{});
    QVERIFY(!job.pages.isEmpty());
    const auto output=tmp.filePath("diagram.pdf"); QVERIFY(ExportManager::write(output,job));
    QProcess extract;extract.start("pdftotext",{output,"-"}); QVERIFY(extract.waitForFinished());
    const auto plain=extract.readAllStandardOutput(); QVERIFY(plain.contains("Person")); QVERIFY(plain.contains("Student"));
}

QTEST_MAIN(WorkspaceTest)
#include "workspace.moc"
