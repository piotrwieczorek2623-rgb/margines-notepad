#include "export.h"
#include <QPdfWriter>
#include <QSaveFile>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <numeric>
#include <vector>

QSizeF ExportOptions::sheet() const {
    QSizeF size=QPageSize(a3?QPageSize::A3:QPageSize::A4).size(QPageSize::Point);
    if(landscape) size.transpose();
    return size;
}
namespace {
using Items=std::vector<std::unique_ptr<CanvasObject>>;
Items build(const DocumentManager &doc) {
    Items items;
    for(const auto &o : doc.objects) items.emplace_back(makeItem(o));
    std::stable_sort(items.begin(),items.end(),[](const auto &a,const auto &b){return a->data.z<b->data.z;});
    return items;
}
struct Interval { qreal top,bottom; };
void render(QPainter &p,const Items &items,const ExportJob &job,int number) {
    const auto &page=job.pages[number];
    const auto margin=job.options.padding();
    p.setRenderHints(QPainter::Antialiasing|QPainter::TextAntialiasing|QPainter::SmoothPixmapTransform);
    p.fillRect(QRectF(QPointF(),page.sheet),job.options.background);
    p.save();
    p.translate(margin,margin);
    p.scale(page.scale,page.scale);
    p.translate(-page.source.topLeft());
    p.setClipRect(page.source);
    for(const auto &item : items) {
        if(!item->sceneBoundingRect().intersects(page.source)) continue;
        if(umlNode(item->data.kind) || umlEdge(item->data.kind)) item->setDarkPaper(job.options.background.lightness()<120);
        p.save();
        p.translate(item->pos());
        p.rotate(item->rotation());
        const bool canSplit=item->data.kind==Kind::Text || item->data.kind==Kind::Code || item->data.kind==Kind::Cell;
        if(canSplit && qFuzzyIsNull(item->rotation()) &&
           (item->data.pos.y()<page.source.top() || item->data.pos.y()+item->data.size.height()>page.source.bottom())) {
            static_cast<const TextObject *>(item.get())->renderSlice(p,page.source.translated(-item->pos()));
        } else item->render(p);
        p.restore();
    }
    p.restore();
    if(job.options.numbers) {
        p.setPen(job.options.background.lightness()<120?Qt::white:QColor("#52617a"));
        p.setFont(QFont("Sans Serif",9));
        p.drawText(QRectF(0,page.sheet.height()-margin-15,page.sheet.width(),14),Qt::AlignCenter,QString::number(number+1));
    }
}
}
ExportJob PaginationEngine::plan(DocumentManager doc,ExportOptions settings,const QVector<qreal> &manual) {
    for(auto &o : doc.objects) if(o.kind==Kind::Cell) { o.collapsed=false; fitText(o); }
    doc.resolve();
    ExportJob job{std::move(doc),settings,{},{}};
    const auto items=build(job.document);
    if(items.empty()) return job;
    const auto sheet=settings.sheet();
    const auto margin=settings.padding();
    const qreal usableW=sheet.width()-2*margin;
    const qreal usableH=sheet.height()-2*margin-(settings.numbers?18:0);
    QRectF bounds;
    QVector<QRectF> boxes;
    QHash<QString,int> nodes,groups;
    QVector<int> parent(items.size());
    std::iota(parent.begin(),parent.end(),0);
    auto root=[&](int i){
        while(parent[i]!=i) { parent[i]=parent[parent[i]]; i=parent[i]; }
        return i;
    };
    auto join=[&](int a,int b){parent[root(a)]=root(b);};
    for(size_t i=0;i<items.size();++i) {
        const auto &o=items[i]->data;
        const auto rect=items[i]->sceneBoundingRect();
        boxes.append(rect);
        bounds=bounds.united(rect);
        nodes.insert(o.id,int(i));
        if(!o.group.isEmpty()) {
            if(groups.contains(o.group)) join(int(i),groups[o.group]);
            else groups.insert(o.group,int(i));
        }
    }
    const auto base=qMin(settings.autoScale?1.:.75,usableW/qMax(1.,bounds.width()));
    if(settings.continuous) {
        // Most PDF viewers support pages up to 200 inches without a UserUnit entry.
        const auto scale=qMin(base,(14400-2*margin-22)/qMax(1.,bounds.height()));
        job.pages.append({bounds,{sheet.width(),bounds.height()*scale+2*margin+(settings.numbers?22:0)},scale});
        return job;
    }
    for(size_t i=0;i<items.size();++i) {
        const auto &o=items[i]->data;
        if(nodes.contains(o.from)) join(int(i),nodes[o.from]);
        if(nodes.contains(o.to)) join(int(i),nodes[o.to]);
    }
    QHash<int,QVector<int>> components;
    for(int i=0;i<int(items.size());++i) components[root(i)].append(i);
    QVector<Interval> occupied;
    for(const auto &component : std::as_const(components)) {
        const int i=component.first();
        const auto &o=items[size_t(i)]->data;
        if(component.size()==1 && (o.kind==Kind::Text || o.kind==Kind::Code || o.kind==Kind::Cell) && qFuzzyIsNull(o.angle) && boxes[i].height()*base>usableH) {
            const auto doc=textDocument(o);
            doc->documentLayout()->documentSize();
            for(auto block=doc->begin();block.isValid();block=block.next()) {
                const auto blockBox=doc->documentLayout()->blockBoundingRect(block);
                auto *layout=block.layout();
                for(int line=0;line<layout->lineCount();++line) {
                    const auto row=layout->lineAt(line);
                    const auto y=o.pos.y()+blockBox.top()+row.y();
                    occupied.append({y,y+row.height()});
                }
            }
        } else {
            QRectF rect;
            for(int index : component) rect=rect.united(boxes[index]);
            occupied.append({rect.top(),rect.bottom()});
        }
    }
    std::sort(occupied.begin(),occupied.end(),[](auto a,auto b){return a.top<b.top;});
    QVector<Interval> bands;
    for(auto interval : std::as_const(occupied)) {
        if(!bands.isEmpty() && interval.top<bands.last().bottom-.01)
            bands.last().bottom=qMax(bands.last().bottom,interval.bottom);
        else bands.append(interval);
    }
    if(bands.isEmpty()) bands.append({bounds.top(),bounds.bottom()});
    // A cut is legal anywhere between two disjoint occupied bands.
    for(qsizetype i=1;i<bands.size();++i) job.safeBreaks.append((bands[i-1].bottom+bands[i].top)/2);
    QSet<qsizetype> stops;
    for(qreal cut : manual) {
        if(!job.safeBreaks.isEmpty()) {
            const auto nearest=std::min_element(job.safeBreaks.cbegin(),job.safeBreaks.cend(),[cut](qreal a,qreal b){
                return std::abs(a-cut)<std::abs(b-cut);
            });
            stops.insert(nearest-job.safeBreaks.cbegin()+1);
        }
    }
    qsizetype start=0;
    while(start<bands.size()) {
        const qreal top=start==0?bounds.top():bands[start].top;
        qsizetype end=start+1;
        while(end<bands.size() && !stops.contains(end) && (bands[end].bottom-top)*base<=usableH) ++end;
        const qreal bottom=end==bands.size()?bounds.bottom():bands[end-1].bottom;
        const qreal height=qMax(1.,bottom-top);
        job.pages.append({{bounds.left(),top,bounds.width(),height},sheet,qMin(base,usableH/height)});
        start=end;
    }
    return job;
}
QVector<QImage> ExportManager::preview(const ExportJob &job) {
    const auto items=build(job.document);
    QVector<QImage> result;
    for(int i=0;i<job.pages.size();++i) {
        const auto sheet=job.pages[i].sheet;
        const auto scale=qMin(500./sheet.width(),950./sheet.height());
        QImage image((sheet*scale).toSize().expandedTo({1,1}),QImage::Format_RGB32);
        image.fill(job.options.background);
        QPainter p(&image);
        p.scale(scale,scale);
        render(p,items,job,i);
        p.end();
        result.append(std::move(image));
    }
    return result;
}
bool ExportManager::write(const QString &path,const ExportJob &job) {
    if(job.pages.isEmpty()) return false;
    QSaveFile file(path);
    if(!file.open(QIODevice::WriteOnly)) return false;
    const auto items=build(job.document);
    {
        QPdfWriter pdf(&file);
        pdf.setResolution(72);
        pdf.setTitle(job.document.title);
        pdf.setCreator("Margines");
        pdf.setPageSize(QPageSize(job.pages.first().sheet,QPageSize::Point,"Margines",QPageSize::ExactMatch));
        pdf.setPageMargins(QMarginsF(),QPageLayout::Point);
        QPainter p(&pdf);
        if(!p.isActive()) return false;
        for(int i=0;i<job.pages.size();++i) {
            if(i && !pdf.newPage()) return false;
            render(p,items,job,i);
        }
        p.end();
    }
    return file.commit();
}
void ExportManager::showDialog(QWidget *parent,DocumentManager doc,const QString &directory) {
    if(doc.objects.isEmpty()) { QMessageBox::information(parent,"Eksport PDF","Dodaj treść przed eksportem."); return; }
    QDialog dialog(parent);
    dialog.setWindowTitle("Eksport PDF");
    dialog.resize(940,690);
    auto *outer=new QHBoxLayout(&dialog);
    auto *options=new QWidget;
    auto *form=new QFormLayout(options);
    options->setFixedWidth(305);
    outer->addWidget(options);
    QComboBox format,orientation;
    format.addItems({"A4","A3"}); orientation.addItems({"Pionowa","Pozioma"});
    QDoubleSpinBox margin; margin.setRange(5,48); margin.setValue(15); margin.setSuffix(" mm");
    QCheckBox scale("Dopasuj do strony"),numbers("Numeracja stron"),continuous("Jedna długa strona");
    scale.setChecked(true); numbers.setChecked(true);
    QPushButton color("Białe"),update("Odśwież podgląd"),save("Zapisz PDF…");
    save.setObjectName("primary");
    QLineEdit manual;
    manual.setPlaceholderText("np. 420, 1150");
    QLabel breaks, status;
    breaks.setWordWrap(true); status.setWordWrap(true);
    form->addRow("Format",&format); form->addRow("Orientacja",&orientation); form->addRow("Margines",&margin);
    form->addRow(&scale); form->addRow(&numbers); form->addRow(&continuous); form->addRow("Tło",&color);
    form->addRow("Ręczne podziały Y",&manual);
    auto *hint=new QLabel("Podaj współrzędne płótna. Podział zostanie przesunięty do najbliższego bezpiecznego miejsca.");
    hint->setWordWrap(true); form->addRow(hint);
    form->addRow(&update); form->addRow(&breaks); form->addRow(&save); form->addRow(&status);
    auto *scroll=new QScrollArea;
    scroll->setObjectName("pdfPreview");
    scroll->setWidgetResizable(true);
    outer->addWidget(scroll,1);
    QColor background=Qt::white;
    ExportJob job;
    using Result=std::pair<ExportJob,QVector<QImage>>;
    auto *watcher=new QFutureWatcher<Result>(&dialog);
    auto *writer=new QFutureWatcher<bool>(&dialog);
    bool stale=true, writing=false;
    auto refresh=[&]{
        if(watcher->isRunning() || writing) return;
        save.setEnabled(false); update.setEnabled(false); stale=false; status.setText("Obliczanie podziału…");
        const ExportOptions settings{format.currentIndex()==1,orientation.currentIndex()==1,scale.isChecked(),
            numbers.isChecked(),continuous.isChecked(),margin.value(),background};
        QVector<qreal> cuts;
        for(const auto &part : manual.text().split(',',Qt::SkipEmptyParts)) {
            bool ok;
            const auto y=part.trimmed().toDouble(&ok);
            if(ok) cuts.append(y);
        }
        watcher->setFuture(QtConcurrent::run([doc,settings,cuts]{
            auto plan=PaginationEngine::plan(doc,settings,cuts);
            auto images=preview(plan);
            return Result{std::move(plan),std::move(images)};
        }));
    };
    auto invalidate=[&]{stale=true; save.setEnabled(false); status.setText("Ustawienia zmienione. Odśwież podgląd.");};
    QObject::connect(&format,&QComboBox::currentIndexChanged,&dialog,invalidate);
    QObject::connect(&orientation,&QComboBox::currentIndexChanged,&dialog,invalidate);
    QObject::connect(&margin,&QDoubleSpinBox::valueChanged,&dialog,invalidate);
    for(auto *box : {&scale,&numbers,&continuous}) QObject::connect(box,&QCheckBox::toggled,&dialog,invalidate);
    QObject::connect(&manual,&QLineEdit::textChanged,&dialog,invalidate);
    QObject::connect(&color,&QPushButton::clicked,&dialog,[&]{
        const auto value=QColorDialog::getColor(background,&dialog);
        if(value.isValid()) { background=value; color.setText(value.name()); invalidate(); }
    });
    QObject::connect(&update,&QPushButton::clicked,&dialog,refresh);
    QObject::connect(watcher,&QFutureWatcher<Result>::finished,&dialog,[&]{
        auto result=watcher->result();
        job=std::move(result.first);
        auto *pages=new QWidget;
        pages->setObjectName("pdfPages");
        auto *column=new QVBoxLayout(pages);
        column->setContentsMargins(14,14,14,18);
        column->setSpacing(12);
        QStringList positions;
        for(int i=0;i<result.second.size();++i) {
            if(i) positions.append(QString::number(qRound(job.pages[i].source.top())));
            auto *description=new QLabel(QString("Strona %1 · Y %2–%3").arg(i+1).arg(qRound(job.pages[i].source.top())).arg(qRound(job.pages[i].source.bottom())));
            auto *image=new QLabel;
            image->setObjectName("pdfSheet");
            image->setPixmap(QPixmap::fromImage(result.second[i]));
            column->addWidget(description,0,Qt::AlignHCenter);
            column->addWidget(image,0,Qt::AlignHCenter);
        }
        column->addStretch();
        scroll->setWidget(pages);
        breaks.setText(positions.isEmpty()?QString():QString("Początki kolejnych stron: %1").arg(positions.join(", ")));
        if(!stale) status.setText(QString("Liczba stron: %1").arg(job.pages.size()));
        update.setEnabled(true);
        save.setEnabled(!stale && !job.pages.isEmpty());
    });
    QObject::connect(&save,&QPushButton::clicked,&dialog,[&]{
        QString name=job.document.title;
        name.replace(QRegularExpression(R"([/\\:*?"<>|])"),"_");
        auto path=QFileDialog::getSaveFileName(&dialog,"Zapisz PDF",QDir(directory).filePath(name+".pdf"),"PDF (*.pdf)");
        if(path.isEmpty()) return;
        if(!path.endsWith(".pdf",Qt::CaseInsensitive)) path+=".pdf";
        save.setEnabled(false); update.setEnabled(false); writing=true; status.setText("Zapisywanie…");
        writer->setFuture(QtConcurrent::run([path,job]{return write(path,job);}));
    });
    QObject::connect(writer,&QFutureWatcher<bool>::finished,&dialog,[&]{
        writing=false;
        if(writer->result()) dialog.accept();
        else { status.setText("Zapis nie powiódł się."); save.setEnabled(!stale); update.setEnabled(true); }
    });
    refresh();
    dialog.exec();
}
