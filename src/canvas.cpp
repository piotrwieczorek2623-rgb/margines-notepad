#include "uml.h"
#include "theme.h"
#include "canvas.h"
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
constexpr auto objectMime="application/x-margines-note";
constexpr qreal spacing=24;
const QColor accent("#6378ea");
QPainterPath stroked(const QPainterPath &path,qreal width) {
    QPainterPathStroker stroker;
    stroker.setWidth(width);
    stroker.setCapStyle(Qt::RoundCap);
    return stroker.createStroke(path);
}
void arrowHead(QPainter &p,QPointF tip,QPointF other,qreal width) {
    QLineF direction(tip,other);
    if (direction.length()<.1) return;
    direction.setLength(qMax(10.,width*3));
    auto left=direction;
    auto right=direction;
    left.setAngle(direction.angle()+26);
    right.setAngle(direction.angle()-26);
    p.drawPolyline(QPolygonF{left.p2(),tip,right.p2()});
}
QString cleanClipboardHtml(QString html) {
    html.remove(QRegularExpression(R"(<img\b[^>]*>)",QRegularExpression::CaseInsensitiveOption));
    return html;
}
class InlineEditor final : public QGraphicsTextItem {
public:
    std::function<void(bool)> paste;
    void keyPressEvent(QKeyEvent *event) override {
        if (event->matches(QKeySequence::Paste)) { paste(false); return; }
        if (event->keyCombination()==ShortcutManager::command(Qt::Key_V,true)[0]) { paste(true); return; }
        QGraphicsTextItem::keyPressEvent(event);
    }
};
class Change final : public QUndoCommand {
public:
    Change(CanvasManager *canvas,DocumentManager before,DocumentManager after,QString title)
        : QUndoCommand(title), canvas(canvas), before(std::move(before)), after(std::move(after)) {}
    void undo() override { canvas->apply(before); }
    void redo() override {
        if (first) { first=false; return; }
        canvas->apply(after);
    }
private:
    CanvasManager *canvas;
    DocumentManager before,after;
    bool first=true;
};
}

CanvasObject::CanvasObject(Object object):data(std::move(object)) {
    setPos(data.pos);
    setZValue(data.z);
    setRotation(data.angle);
}
QPainterPath CanvasObject::outline() const { QPainterPath p; p.addRect(data.box()); return p; }
QRectF CanvasObject::boundingRect() const {
    const auto pad=qMax(data.kind==Kind::Card ? 16. : 3.,data.width/2+2.);
    return outline().boundingRect().adjusted(-pad,-pad,pad,pad);
}
QPainterPath CanvasObject::shape() const {
    const auto p=outline();
    return data.drawing() || data.kind==Kind::Frame ? stroked(p,qMax(10.,data.width)) : p;
}
void CanvasObject::paint(QPainter *p,const QStyleOptionGraphicsItem *,QWidget *) { render(*p); }
static void drawTextDocument(QPainter &p,const QTextDocument &doc,QColor ink) {
    QAbstractTextDocumentLayout::PaintContext context;
    context.palette.setColor(QPalette::Text,ink);
    doc.documentLayout()->draw(&p,context);
}
void CanvasObject::updateObject(const Object &object) {
    prepareGeometryChange();
    const bool layout=umlNode(object.kind) || object.kind==Kind::Cell || data.label!=object.label || data.html!=object.html || data.size.width()!=object.size.width() || data.ink!=object.ink;
    data=object;
    if(layout) rebuild();
    setPos(data.pos);
    setZValue(data.z);
    setRotation(data.angle);
    update();
}
TextObject::TextObject(Object object):CanvasObject(std::move(object)) { rebuild(); }
void CanvasObject::setDarkPaper(bool dark) {
    if(darkPaper==dark) return;
    darkPaper=dark;
    if(data.kind==Kind::Cell) rebuild();
    update();
}
void TextObject::rebuild() { text=textDocument(data,darkPaper); }
void TextObject::renderBackdrop(QPainter &p) const {
    if(data.kind==Kind::Cell) {
        const auto colors=ThemeManager::cell(darkPaper);
        p.setPen(QPen(QColor(colors.border),1)); p.setBrush(QColor(colors.base));
        p.drawRoundedRect(data.box(),10,10);
    } else if(data.kind==Kind::Code) {
        p.setPen(QPen(QColor("#cdd7ec"),1));
        p.setBrush(QColor("#eef2fb"));
        p.drawRoundedRect(data.box(),10,10);
    } else if(data.fill.alpha()) {
        p.setPen(Qt::NoPen);
        p.setBrush(data.fill);
        p.drawRoundedRect(data.box(),6,6);
    }
}
void TextObject::render(QPainter &p) const {
    renderBackdrop(p);
    if(!editing) drawTextDocument(p,*text,data.kind==Kind::Cell ? QColor(ThemeManager::cell(darkPaper).ink) : darkPaper && !data.fill.alpha() && data.kind!=Kind::Code && data.ink==QColor("#26334a") ? QColor("#dce4f7") : data.ink);
}
void TextObject::renderSlice(QPainter &p,const QRectF &slice) const {
    renderBackdrop(p);
    text->documentLayout()->documentSize();
    p.setPen(data.ink);
    for(auto block=text->begin();block.isValid();block=block.next()) {
        auto *layout=block.layout();
        const auto box=text->documentLayout()->blockBoundingRect(block);
        for(int i=0;i<layout->lineCount();++i) {
            const auto line=layout->lineAt(i);
            const auto center=box.top()+line.y()+line.height()/2;
            if(center<slice.top() || center>=slice.bottom()) continue;
            if(i==0 && block.textList()) {
                const auto marker=block.textList()->itemText(block);
                const auto x=box.left()+line.x()-QFontMetricsF(text->defaultFont()).horizontalAdvance(marker)-6;
                p.setFont(text->defaultFont());
                p.drawText(QPointF(x,box.top()+line.y()+line.ascent()),marker);
            }
            line.draw(&p,box.topLeft());
        }
    }
}
FormulaObject::FormulaObject(Object object):CanvasObject(std::move(object)) { rebuild(); }
void FormulaObject::rebuild() { math=std::make_unique<MathLayout>(data.label); }
void FormulaObject::render(QPainter &p) const {
    if(data.fill.alpha()) {
        p.setPen(Qt::NoPen);
        p.setBrush(data.fill);
        p.drawRoundedRect(data.box(),6,6);
    }
    math->draw(p,{8,8},darkPaper && !data.fill.alpha() && data.ink==QColor("#26334a") ? QColor("#dce4f7") : data.ink);
}
ImageObject::ImageObject(Object object):CanvasObject(std::move(object)) {
#ifdef MARGINES_SVG
    if(data.image.isNull()) svg=std::make_unique<QSvgRenderer>(data.asset);
#endif
}
QRectF ImageObject::boundingRect() const {
    return CanvasObject::boundingRect().adjusted(0,0,0,data.label.isEmpty()?0:27);
}
QPainterPath ImageObject::shape() const { QPainterPath p; p.addRect(boundingRect()); return p; }
void ImageObject::render(QPainter &p) const {
#ifdef MARGINES_SVG
    if(svg && svg->isValid()) svg->render(&p,data.box());
    else
#endif
        p.drawImage(data.box(),data.image);
    if(!data.label.isEmpty()) {
        p.setPen(darkPaper && data.ink==QColor("#26334a") ? QColor("#dce4f7") : data.ink);
        p.drawText(QRectF(0,data.size.height()+3,data.size.width(),22),Qt::AlignCenter,
                   QFontMetricsF(p.font()).elidedText(data.label,Qt::ElideRight,int(data.size.width())));
    }
}
ShapeObject::ShapeObject(Object object):CanvasObject(std::move(object)) { rebuild(); }
static qreal labelWidthFactor(Kind kind) {
    if(kind==Kind::Diamond || kind==Kind::Triangle) return .6;
    if(kind==Kind::Ellipse) return .76;
    return 1.;
}
static QPointF labelPosition(const Object &object,qreal height) {
    if(object.kind==Kind::Frame) return {};
    const auto center=object.kind==Kind::Triangle ? .69 : .5;
    return {(1-labelWidthFactor(object.kind))*object.size.width()/2,
            qMax(0.,object.size.height()*center-height/2)};
}
void ShapeObject::rebuild() {
    text=data.html.isEmpty()?nullptr:textDocument(data);
    if(text) text->setTextWidth(data.size.width()*labelWidthFactor(data.kind));
}
QPainterPath ShapeObject::outline() const {
    const auto b=data.box();
    QPainterPath path;
    switch(data.kind) {
    case Kind::Card: {
        const auto radius=qMin(data.card.radius,qMin(b.width(),b.height())/2);
        path.addRoundedRect(b,radius,radius);
        break;
    }
    case Kind::Ellipse: path.addEllipse(b); break;
    case Kind::Rounded: case Kind::Callout: path.addRoundedRect(b,14,14); break;
    case Kind::Diamond:
        path.addPolygon(QPolygonF{{b.center().x(),0},{b.right(),b.center().y()},{b.center().x(),b.bottom()},{0,b.center().y()}});
        path.closeSubpath(); break;
    case Kind::Triangle:
        path.addPolygon(QPolygonF{{b.center().x(),0},b.bottomRight(),b.bottomLeft()});
        path.closeSubpath(); break;
    case Kind::Pen: case Kind::Marker:
        if(!data.points.isEmpty()) {
            path.moveTo(data.points.first());
            for(auto point : data.points) path.lineTo(point);
        }
        break;
    default: path.addRect(b); break;
    }
    return path;
}
namespace {
struct CardPalette { QColor fill,border,shadow; };
CardPalette cardPalette(int preset,bool dark) {
    static constexpr const char *colors[2][5][3]={
        {{"#eef1f6","#c8ced9","#566680"}, {"#e6f0ff","#a9c5eb","#4276bc"},
         {"#e6f4ec","#a9ceb8","#48916a"}, {"#fff4db","#dec38a","#9f762c"},
         {"#f2ebff","#cdb6e9","#8557b7"}},
        {{"#272f3e","#465163","#080b14"}, {"#23344e","#405d84","#0c162b"},
         {"#223b35","#3d6557","#091d15"}, {"#3d3426","#69563b","#251909"},
         {"#352a48","#644e7e","#170d26"}}
    };
    const auto &style=colors[dark][qBound(0,preset,4)];
    return {QColor(style[0]),QColor(style[1]),QColor(style[2])};
}
constexpr int defaultCardPadding=20;
}
void ShapeObject::render(QPainter &p) const {
    if(data.kind==Kind::Card) {
        const auto colors=cardPalette(data.card.preset,darkPaper);
        const auto path=outline();
        p.save();
        p.setOpacity(p.opacity()*data.card.opacity);
        if(data.card.shadowEnabled && data.card.shadow>0) {
            p.translate(0,3);
            p.setBrush(Qt::NoBrush);
            for(int spread : {12,8,4}) {
                auto color=colors.shadow;
                color.setAlphaF(data.card.shadow*(spread==12?.04:spread==8?.07:.14));
                p.setPen(QPen(color,spread,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
                p.drawPath(path);
            }
            p.translate(0,-3);
        }
        p.setPen(QPen(data.card.border.isValid()?data.card.border:colors.border,data.width));
        p.setBrush(data.card.fill.isValid()?data.card.fill:colors.fill);
        p.drawPath(path);
        p.restore();
        return;
    }
    p.setPen(QPen(data.stroke,data.width,data.dashed ? Qt::DashLine : Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    p.setBrush(data.drawing() || data.kind==Kind::Frame ? QBrush(Qt::NoBrush) : QBrush(data.fill));
    if(data.kind==Kind::Marker) p.setOpacity(.34);
    p.drawPath(outline());
    if(text && !editing) {
        p.save();
        if(data.kind!=Kind::Frame) p.setClipPath(outline());
        p.translate(labelPosition(data,text->size().height()));
        drawTextDocument(p,*text,data.ink);
        p.restore();
    }
}
QPainterPath ArrowObject::outline() const {
    QPainterPath path(QPointF(0,0));
    const auto e=data.end;
    if(data.route==1) {
        path.lineTo(e.x()/2,0);
        path.lineTo(e.x()/2,e.y());
        path.lineTo(e);
    } else if(data.route==2) {
        const auto normal=QPointF(-e.y(),e.x())*.22;
        const auto distance=QLineF({},e).length()*.34;
        const auto start=data.fromDirection.isNull() ? e*.25+normal : data.fromDirection*distance;
        const auto finish=data.toDirection.isNull() ? e*.75+normal : e+data.toDirection*distance;
        path.cubicTo(start,finish,e);
    } else path.lineTo(e);
    return path;
}
static QRectF labelRect(const Object &object,const QPainterPath &path) {
    if(object.label.isEmpty()) return {};
    const auto center=path.pointAtPercent(.5);
    const auto width=QFontMetricsF(QFont()).horizontalAdvance(object.label)+16;
    return {center.x()-width/2,center.y()-30,width,23};
}
QRectF ArrowObject::boundingRect() const {
    auto bounds=outline().boundingRect();
    const auto pad=qMax(12.,data.width*3+2);
    return bounds.adjusted(-pad,-pad,pad,pad).united(labelRect(data,outline()));
}
QPainterPath ArrowObject::shape() const {
    auto p=stroked(outline(),qMax(13.,data.width));
    if(!data.label.isEmpty()) p.addRect(labelRect(data,outline()));
    return p;
}
void ArrowObject::render(QPainter &p) const {
    const auto path=outline();
    QPen pen(data.stroke,data.width,data.dashed?Qt::DashLine:Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    p.drawPath(path);
    pen.setStyle(Qt::SolidLine);
    p.setPen(pen);
    if(data.heads) arrowHead(p,data.end,path.pointAtPercent(.99),data.width);
    if(data.heads==2) arrowHead(p,{},path.pointAtPercent(.01),data.width);
    if(!data.label.isEmpty()) {
        p.setFont(QFont());
        p.setPen(darkPaper && data.ink==QColor("#26334a") ? QColor("#dce4f7") : data.ink);
        p.drawText(labelRect(data,path),Qt::AlignCenter,data.label);
    }
}
CanvasObject *makeItem(const Object &o) {
    if(umlNode(o.kind)) return new UmlNodeItem(o);
    if(umlEdge(o.kind)) return new UmlEdgeItem(o);
    if(o.connector()) return new ArrowObject(o);
    if(o.kind==Kind::Image) return new ImageObject(o);
    if(o.kind==Kind::Formula) return new FormulaObject(o);
    if(o.flowing()) return new TextObject(o);
    return new ShapeObject(o);
}
void fitText(Object &o) {
    if(umlNode(o.kind)) {fitUml(o);return;}
    if(o.kind==Kind::Formula) {
        const auto intrinsic=MathLayout(o.label).size();
        o.size=QSizeF(intrinsic.width()+16,intrinsic.height()+16).expandedTo({44,30});
        return;
    }
    if(o.flowing()) {
        if(o.kind==Kind::Cell) o.size.setWidth(qMax(420.,o.size.width()));
        const auto extent=textDocument(o)->size();
        o.size.setWidth(qMax(o.size.width(),extent.width()));
        o.size.setHeight(qMax(26.,extent.height()));
    }
}
void SelectionManager::align(DocumentManager &doc,const QSet<QString> &ids,int mode) {
    QVector<Object *> items;
    for(auto &o : doc.objects) if(ids.contains(o.id) && !o.locked && !o.connector()) items.append(&o);
    if(items.size()<2) return;
    const bool vertical=mode==1 || mode==3 || mode==5 || mode==7;
    auto coordinate=[vertical](const Object *o){ return vertical ? o->pos.y() : o->pos.x(); };
    auto extent=[vertical](const Object *o){ return vertical ? o->size.height() : o->size.width(); };
    auto move=[vertical](Object *o,qreal x){ if(vertical) o->pos.setY(x); else o->pos.setX(x); };
    std::sort(items.begin(),items.end(),[&](auto *a,auto *b){return coordinate(a)<coordinate(b);});
    qreal low=coordinate(items.first()), high=low, total=0;
    for(auto *o : items) {
        total+=extent(o);
        high=qMax(high,coordinate(o)+extent(o));
    }
    const auto gap=(high-low-total)/(items.size()-1);
    qreal current=low;
    for(auto *o : items) {
        if(mode<2) move(o,low);
        else if(mode<4) move(o,high-extent(o));
        else if(mode<6) move(o,(low+high-extent(o))/2);
        else { move(o,current); current+=extent(o)+gap; }
    }
}
QVector<Object> SelectionManager::clone(const QVector<Object> &input,QPointF offset) {
    auto output=input;
    QHash<QString,QString> ids,groups;
    for(const auto &o : input) {
        ids[o.id]=uid();
        if(!o.group.isEmpty() && !groups.contains(o.group)) groups[o.group]=uid();
    }
    for(auto &o : output) {
        o.id=ids.value(o.id);
        for(auto &heading:o.headingIds) heading=uid();
        o.group=groups.value(o.group);
        o.from=ids.value(o.from);
        o.to=ids.value(o.to);
        QStringList members;
        for(const auto &member:o.card.members) if(ids.contains(member)) members.append(ids.value(member));
        o.card.members=members;
        for(auto &point:o.uml.waypoints) point+=offset;
        o.pos+=offset;
    }
    return output;
}
void HistoryManager::record(CanvasManager *canvas,DocumentManager before,QString label) {
    push(new Change(canvas,std::move(before),canvas->doc,std::move(label)));
}
std::optional<Kind> ShortcutManager::tool(int key) {
    switch(key) {
    case Qt::Key_B: return Kind::Card;
    case Qt::Key_V: return Kind::Select;
    case Qt::Key_T: return Kind::Text;
    case Qt::Key_A: return Kind::Arrow;
    case Qt::Key_L: return Kind::Line;
    case Qt::Key_R: return Kind::Rectangle;
    case Qt::Key_O: return Kind::Ellipse;
    case Qt::Key_P: return Kind::Pen;
    default: return {};
    }
}

CanvasManager::CanvasManager(QWidget *parent):QGraphicsView(parent),history(this),world(this) {
    auto completed=[this](QString id,QString output,QString status,qint64 elapsed){
        const auto before=doc;
        auto *o=doc.find(id);
        if(!o || o->kind!=Kind::Cell) return;
        o->output=output; o->runStatus=status; o->elapsed=elapsed;
        fitText(*o);
        if(cellEditor && cellId==id) cellEditor->display(*o);
        commit(before,"Wynik komórki");
    };
    const auto progress=[this](QString id,QString output,qint64 elapsed){
        if(cellEditor && cellId==id) {
            if(const auto *o=std::as_const(doc).find(id)) {
                Object preview=*o; preview.output=output; preview.elapsed=elapsed;
                cellEditor->display(preview);
            }
        }
    };
    connect(&independent,&CellRunner::progress,this,progress);
    connect(&kernel,&CellRunner::progress,this,progress);
    connect(&independent,&CellRunner::result,this,completed);
    connect(&kernel,&CellRunner::result,this,completed);
    history.setUndoLimit(80);
    setScene(&world);
    setSceneRect(-480,-240,2200,2200);
    setAlignment(Qt::AlignLeft|Qt::AlignTop);
    setRenderHints(QPainter::Antialiasing|QPainter::TextAntialiasing|QPainter::SmoothPixmapTransform);
    setTransformationAnchor(AnchorUnderMouse);
    setViewportUpdateMode(BoundingRectViewportUpdate);
    setMouseTracking(true);
    setAcceptDrops(true);
    viewport()->setAcceptDrops(true);
    connect(verticalScrollBar(),&QScrollBar::valueChanged,this,[this](int value){
        auto *bar=verticalScrollBar();
        if(bar->maximum()-value<220 && value>bar->minimum()) {
            auto rect=sceneRect();
            rect.setHeight(rect.height()+1000);
            setSceneRect(rect);
        }
    });
}
void CanvasManager::load(DocumentManager document) {
    stopCells();
    if(headingMotion) headingMotion->stop();
    headingGlow=0;
    finishEdit();
    choose(Kind::Select);
    ++generation;
    history.clear();
    selected.clear();
    apply(std::move(document));
    centerOn(410,320);
}
void CanvasManager::apply(DocumentManager document) {
    if(cellEditor) finishEdit();
    doc=std::move(document);
    sync();
    emit changed();
}
void CanvasManager::commit(DocumentManager previous,const QString &label) {
    sync();
    bool textChanged=doc.objects.size()!=previous.objects.size();
    if(!textChanged) for(qsizetype i=0;i<doc.objects.size();++i) {
        const auto &a=std::as_const(doc.objects)[i];
        const auto &b=std::as_const(previous.objects)[i];
        if(a.id!=b.id || a.html!=b.html || a.headingIds!=b.headingIds) {textChanged=true;break;}
    }
    if(textChanged) {
        QSet<QString> known(doc.headingCreation.cbegin(),doc.headingCreation.cend());
        if(previous.headingCreation.isEmpty()) for(const auto &o:previous.objects) if(hasHeadingStyles(o)) {
            const auto text=textDocument(o);
            for(auto block=text->begin();block.isValid();block=block.next()) {
                const int level=block.blockFormat().headingLevel();
                if(level<1 || level>3 || block.text().trimmed().isEmpty()) continue;
                const auto id=headingId(o,block.blockNumber());
                if(!known.contains(id)) {known.insert(id);doc.headingCreation.append(id);}
            }
        }
        for(const auto &h:headings()) if(!known.contains(h.id)) {
            known.insert(h.id); doc.headingCreation.append(h.id);
        }
    }
    history.record(this,std::move(previous),label);
    emit changed();
}
void CanvasManager::sync() {
    doc.resolve();
    QSet<QString> active;
    const auto &objects=std::as_const(doc.objects);
    for(const auto &o : objects) {
        active.insert(o.id);
        auto *visual=visuals.value(o.id);
        if(visual && visual->data.asset!=o.asset) {
            delete visual;
            visual=nullptr;
        }
        if(!visual) {
            visual=makeItem(o);
            visuals[o.id]=visual;
            visual->setDarkPaper(dark);
            world.addItem(visual);
        } else if(o.kind==Kind::Cell || visual->data.pos!=o.pos || visual->data.end!=o.end || visual->data.size!=o.size ||
                  visual->data.fromDirection!=o.fromDirection || visual->data.toDirection!=o.toDirection ||
                  visual->data.html!=o.html || visual->data.label!=o.label || visual->data.angle!=o.angle ||
                  visual->data.z!=o.z || visual->data.ink!=o.ink || visual->data.fill!=o.fill ||
                  visual->data.stroke!=o.stroke || visual->data.width!=o.width || visual->data.heads!=o.heads ||
                  visual->data.route!=o.route || visual->data.dashed!=o.dashed || visual->data.points!=o.points || visual->data.card!=o.card || visual->data.kind!=o.kind || visual->data.uml!=o.uml ||
                  visual->data.routed!=o.routed || visual->data.umlBezier!=o.umlBezier) {
            visual->updateObject(o);
        }
    }
    for(auto it=visuals.begin();it!=visuals.end();) {
        if(active.contains(it.key())) { ++it; continue; }
        delete it.value();
        it=visuals.erase(it);
    }
    selected.intersect(active);
    expand();
    viewport()->update();
}
void CanvasManager::expand() {
    if(visuals.isEmpty()) return;
    QRectF bounds;
    for(auto *visual : std::as_const(visuals)) bounds=bounds.united(visual->sceneBoundingRect());
    const auto next=sceneRect().united(bounds.adjusted(-400,-300,500,700));
    if(next!=sceneRect()) setSceneRect(next);
}
void CanvasManager::choose(Kind kind) {
    finishEdit();
    if(gesture) { doc=std::move(*gesture); gesture.reset(); sync(); }
    selecting=false; moved=false; handle=0; guides.clear(); marquee={};
    tools.active=kind;
    tools.draft.reset();
    umlHover.clear();
    updateDraft();
    viewport()->setCursor(kind==Kind::Select ? Qt::ArrowCursor : Qt::CrossCursor);
    emit toolChanged(kind);
    viewport()->update();
}
void CanvasManager::zoom(qreal factor) {
    const auto current=transform().m11();
    const auto target=qBound(.15,current*factor,4.);
    scale(target/current,target/current);
    emit zoomChanged(qRound(target*100));
}
void CanvasManager::resetZoom() { zoom(1./transform().m11()); }
void CanvasManager::setDark(bool value) {
    dark=value;
    emit themeChanged(dark);
    if(cellEditor) cellEditor->setDark(value);
    if(preview) preview->setDarkPaper(value);
    for(auto *visual : std::as_const(visuals)) visual->setDarkPaper(value);
    viewport()->update();
}
QPointF CanvasManager::insertion() const { return mapToScene(viewport()->rect().center()); }
QPointF CanvasManager::snap(QPointF p) const {
    return doc.snap ? QPointF(qRound(p.x()/spacing)*spacing,qRound(p.y()/spacing)*spacing) : p;
}
QPointF CanvasManager::angled(QPointF start,QPointF end,Qt::KeyboardModifiers mods) const {
    if(!(mods&Qt::ShiftModifier)) return snap(end);
    const auto delta=end-start;
    constexpr auto angle=std::numbers::pi/4;
    const auto radians=qRound(std::atan2(delta.y(),delta.x())/angle)*angle;
    return start+QPointF(std::cos(radians),std::sin(radians))*QLineF(start,end).length();
}
CanvasObject *CanvasManager::hit(QPointF p,bool nodesOnly) const {
    for(auto *i : world.items(p,Qt::IntersectsItemShape,Qt::DescendingOrder,transform())) {
        auto *visual=dynamic_cast<CanvasObject *>(i);
        if(visual && visual!=preview && (!nodesOnly || (!visual->data.connector() && !visual->data.drawing()))) return visual;
    }
    return nullptr;
}
void CanvasManager::anchor(Object &o,bool start,QPointF position) {
    auto &id=start ? o.from : o.to;
    auto &fraction=start ? o.fromAnchor : o.toAnchor;
    auto &direction=start ? o.fromDirection : o.toDirection;
    id.clear();
    direction={};
    auto &automatic=start?o.uml.autoFrom:o.uml.autoTo;
    if(umlEdge(o.kind)) automatic=false;
    if(!tools.attach) return;
    if(umlEdge(o.kind)) {
        const auto *node=umlTarget(position);
        umlHover=node?node->data.id:QString();
        if(!node) return;
        id=node->data.id;
        const auto local=node->mapFromScene(position);
        fraction=umlAnchorAt(node->data,local);
        const auto target=node->mapToScene(umlAnchorPoint(node->data,fraction));
        automatic=node->data.box().contains(local) && QLineF(target,position).length()>12/transform().m11();
        direction=node->mapToScene(umlAnchorNormal(fraction))-node->scenePos();
        if(start) {o.end+=o.pos-target;o.pos=target;}
        else o.end=target-o.pos;
        return;
    }
    auto *node=hit(position,true);
    if(!node) return;
    const auto b=node->data.box();
    QPointF best;
    qreal distance=std::numeric_limits<qreal>::max();
    for(auto p : {QPointF(.5,0),QPointF(1,.5),QPointF(.5,1),QPointF(0,.5)}) {
        const auto candidate=node->mapToScene({p.x()*b.width(),p.y()*b.height()});
        const auto d=QLineF(candidate,position).length();
        if(d<distance) { distance=d; best=p; }
    }
    id=node->data.id;
    fraction=best;
    QTransform rotation;
    rotation.rotate(node->rotation());
    direction=rotation.map((fraction-QPointF(.5,.5))*2);
    const auto target=node->mapToScene({best.x()*b.width(),best.y()*b.height()});
    if(start) { o.end+=o.pos-target; o.pos=target; }
    else o.end=target-o.pos;
}
void CanvasManager::setSelection(QSet<QString> ids) {
    // A linked card and its contents participate in selection like a group.
    bool expanded;
    do {
        expanded=false;
        QSet<QString> groups;
        for(const auto &o : std::as_const(doc.objects)) if(ids.contains(o.id) && !o.group.isEmpty()) groups.insert(o.group);
        for(const auto &o : std::as_const(doc.objects)) {
            const auto count=ids.size();
            if(groups.contains(o.group)) ids.insert(o.id);
            if(o.kind==Kind::Card && (ids.contains(o.id) || std::any_of(o.card.members.begin(),o.card.members.end(),
                    [&ids](const QString &id){return ids.contains(id);}))) {
                ids.insert(o.id);
                for(const auto &id:o.card.members) if(std::as_const(doc).find(id)) ids.insert(id);
            }
            expanded|=count!=ids.size();
        }
    } while(expanded);
    selected=std::move(ids);
    viewport()->update();
}
qreal CanvasManager::cardLayer() const {
    qreal low=0;
    for(const auto &o:std::as_const(doc.objects)) low=qMin(low,o.z);
    return low-1;
}
void CanvasManager::surroundSelection(int padding) {
    finishEdit();
    QRectF bounds;
    for(const auto &id:selected) if(auto *visual=item(id)) bounds=bounds.united(visual->sceneBoundingRect());
    if(bounds.isEmpty()) return;
    Object card;
    card.kind=Kind::Card; card.width=1;
    card.card.padding=qBound(0,padding,100);
    const auto margin=card.card.padding;
    bounds.adjust(-margin,-margin,margin,margin);
    card.pos=bounds.topLeft(); card.size=bounds.size().expandedTo({16,16});
    add(card);
}
void CanvasManager::add(Object object,bool startEditing) {
    const auto before=doc;
    fitText(object);
    if(object.kind==Kind::Card) object.z=cardLayer();
    else for(const auto &o : std::as_const(doc.objects)) object.z=qMax(object.z,o.z+1);
    const auto id=object.id;
    doc.objects.append(std::move(object));
    setSelection({id});
    commit(before,doc.find(id)->kind==Kind::Card?"Utwórz okienko":"Dodaj obiekt");
    if(startEditing) edit(id);
}
CanvasObject *CanvasManager::umlTarget(QPointF p) const {
    const auto tolerance=24/transform().m11();
    CanvasObject *nearest=nullptr;
    qreal distance=tolerance;
    for(auto *hit:world.items(QRectF(p-QPointF(tolerance,tolerance),QSizeF(2*tolerance,2*tolerance)))) {
        auto *node=dynamic_cast<CanvasObject*>(hit);
        if(!node || node==preview || !umlNode(node->data.kind)) continue;
        const auto local=node->mapFromScene(p);
        if(node->shape().contains(local)) return node;
        const auto target=node->mapToScene(umlAnchorPoint(node->data,umlAnchorAt(node->data,local)));
        const auto d=QLineF(p,target).length();
        if(d<distance) {distance=d;nearest=node;}
    }
    return nearest;
}
void CanvasManager::resolveUmlDraft() {
    if(!tools.draft || !umlEdge(tools.draft->kind)) return;
    QVector<Object> nodes;
    for(const auto &o:std::as_const(doc.objects)) if(umlNode(o.kind)) nodes.append(o);
    nodes.append(*tools.draft);
    resolveUml(nodes);
    *tools.draft=nodes.last();
}
void CanvasManager::updateDraft() {
    if(!tools.draft) {
        delete preview;
        preview=nullptr;
        return;
    }
    resolveUmlDraft();
    if(!preview) {
        preview=makeItem(*tools.draft);
        world.addItem(preview);
        preview->setDarkPaper(dark);
        if(tools.draft->kind!=Kind::Card) preview->setOpacity(.7);
    } else preview->updateObject(*tools.draft);
    preview->setZValue(tools.draft->kind==Kind::Card?cardLayer():1e8);
}
void CanvasManager::draftAt(QPointF p,Qt::KeyboardModifiers mods) {
    auto &o=*tools.draft;
    if(o.connector()) {
        o.end=angled(o.pos,p,mods)-o.pos;
        if(!(mods&Qt::ShiftModifier)) anchor(o,false,p);
        else { o.to.clear(); o.toDirection={}; umlHover.clear(); }
    } else if(o.drawing()) {
        if(o.points.isEmpty() || QLineF(o.points.last(),p-o.pos).length()>1.5) o.points.append(p-o.pos);
    } else {
        auto end=snap(p);
        if(mods&Qt::ShiftModifier) {
            const auto delta=end-press;
            const auto size=qMax(std::abs(delta.x()),std::abs(delta.y()));
            end=press+QPointF(std::copysign(size,delta.x()),std::copysign(size,delta.y()));
        }
        const auto rect=QRectF(press,end).normalized();
        o.pos=rect.topLeft();
        o.size=rect.size().expandedTo({16,16});
        if(umlNode(o.kind)) fitUml(o);
    }
    updateDraft();
}
void CanvasManager::drawBackground(QPainter *p,const QRectF &rect) {
    p->fillRect(rect,dark?QColor("#181d29"):QColor("#f8f9fd"));
    if(!doc.grid || transform().m11()<.24) return;
    for(qreal y=std::floor(rect.top()/spacing)*spacing;y<rect.bottom();y+=spacing)
        for(qreal x=std::floor(rect.left()/spacing)*spacing;x<rect.right();x+=spacing)
            p->fillRect(QRectF(x,y,1.35,1.35),dark?QColor("#424c63"):QColor("#c4cee4"));
}
void CanvasManager::drawForeground(QPainter *p,const QRectF &) {
    if(headingGlow>0) {
        auto color=QColor(dark?"#b6baff":"#5965db");
        color.setAlphaF(.24*headingGlow);
        p->setPen(Qt::NoPen); p->setBrush(color);
        p->drawRoundedRect(headingFlash.adjusted(-4,-2,4,2),5,5);
    }
    const auto radius=4/transform().m11();
    QPen pen(accent,0);
    p->setPen(pen);
    for(const auto &id : selected) {
        auto *visual=item(id);
        const auto *o=std::as_const(doc).find(id);
        if(!visual || !o || edited==id) continue;
        QVector<QPointF> handles;
        if(o->connector()) handles={o->pos,o->pos+o->end};
        else {
            const auto polygon=visual->mapToScene(o->drawing()?visual->boundingRect():o->box());
            p->setBrush(Qt::NoBrush);
            p->drawPolygon(polygon);
            if(o->kind==Kind::Card) handles={polygon[0],polygon[1],polygon[2],polygon[3]};
            else if(!o->drawing() && o->kind!=Kind::Formula) handles={polygon[2]};
        }
        if(!o->locked) {
            p->setBrush(dark?QColor("#232a3b"):Qt::white);
            for(auto point : handles) p->drawEllipse(point,radius,radius);
            if(umlEdge(o->kind)) {
                const auto &waypoints=o->uml.manual?o->uml.waypoints:o->routed;
                const int start=o->uml.manual?0:1, end=waypoints.size()-(o->uml.manual?0:1);
                for(int i=start;i<end;++i) {
                    const auto point=waypoints[i];
                    p->drawRect(QRectF(point-QPointF(radius,radius),QSizeF(2*radius,2*radius)));
                }
                if(o->route==1) for(int i=1;i<o->routed.size();++i) {
                    const auto a=o->routed[i-1],b=o->routed[i];
                    if(QLineF(a,b).length()<20/transform().m11()) continue;
                    const auto mid=(a+b)/2;
                    p->drawRoundedRect(QRectF(mid-QPointF(1.6*radius,radius*.7),QSizeF(3.2*radius,1.4*radius)),radius*.4,radius*.4);
                }
            }
        }
    }
    if(auto *node=item(umlHover);node && (tools.draft || handle==1 || handle==2 || umlEdge(tools.active))) {
        p->setPen(QPen(accent,0));p->setBrush(Qt::NoBrush);
        p->drawPath(node->mapToScene(node->outline()));
        p->setBrush(dark?QColor("#232a3b"):Qt::white);
        for(const auto &fraction:{QPointF(.5,0),QPointF(1,.5),QPointF(.5,1),QPointF(0,.5)})
            p->drawEllipse(node->mapToScene(umlAnchorPoint(node->data,fraction)),radius,radius);
        const auto fraction=umlAnchorAt(node->data,node->mapFromScene(lastMouse));
        p->setBrush(accent);
        p->drawEllipse(node->mapToScene(umlAnchorPoint(node->data,fraction)),radius*1.35,radius*1.35);
    }
    if(tools.attach && tools.draft && tools.draft->connector() && !umlEdge(tools.draft->kind)) {
        if(auto *node=hit(lastMouse,true)) {
            const auto b=node->data.box();
            p->setBrush(dark?QColor("#232a3b"):Qt::white);
            for(auto point : {QPointF(b.center().x(),b.top()),QPointF(b.right(),b.center().y()),
                             QPointF(b.center().x(),b.bottom()),QPointF(b.left(),b.center().y())})
                p->drawEllipse(node->mapToScene(point),radius,radius);
        }
    }
    if(selecting) {
        p->setBrush(QColor(99,120,234,32));
        p->drawRect(marquee);
    }
    p->setPen(QPen(QColor("#ad71de"),0,Qt::DashLine));
    for(auto line : guides) p->drawLine(line);
}
void CanvasManager::mousePressEvent(QMouseEvent *e) {
    const auto p=mapToScene(e->pos());
    lastMouse=p;
    if(e->button()==Qt::MiddleButton || (space && e->button()==Qt::LeftButton)) {
        panning=true; pan=e->position(); viewport()->setCursor(Qt::ClosedHandCursor); return;
    }
    if(e->button()!=Qt::LeftButton) { QGraphicsView::mousePressEvent(e); return; }
    if(cellProxy && cellProxy->contains(cellProxy->mapFromScene(p))) { QGraphicsView::mousePressEvent(e); return; }
    if(editor && editor->contains(editor->mapFromScene(p))) { QGraphicsView::mousePressEvent(e); return; }
    finishEdit();
    setFocus();
    press=p; moved=false; handle=0; umlHandleIndex=-1;
    const auto kind=tools.active;
    if(kind!=Kind::Select) {
        if(kind==Kind::Cell || kind==Kind::Text || kind==Kind::Code || kind==Kind::Formula || kind==Kind::Table || kind==Kind::Image) {
            choose(Kind::Select);
            if(kind==Kind::Image) {
                QList<QUrl> urls;
                for(const auto &path : QFileDialog::getOpenFileNames(this,"Dodaj zdjęcia",{},"Zdjęcia (*.png *.jpg *.jpeg *.webp *.svg)"))
                    urls.append(QUrl::fromLocalFile(path));
                importFiles(urls,p);
                return;
            }
            Object o; o.kind=kind; o.pos=snap(p); o.fill=Qt::transparent;
            if(kind==Kind::Cell) { o.language="Python"; o.size.setWidth(540); }
            if(kind==Kind::Table) o.html="<table border='1' cellspacing='0' cellpadding='7'><tr><th>Kolumna A</th><th>Kolumna B</th></tr><tr><td>Wartość</td><td>Wartość</td></tr></table>";
            add(std::move(o),true);
            return;
        }
        if(tools.draft && tools.draft->connector()) {
            draftAt(p,e->modifiers());
            auto o=*tools.draft;
            if(QLineF(o.pos,o.pos+o.end).length()<3) return;
            choose(Kind::Select); add(std::move(o)); return;
        }
        Object o; o.kind=kind; o.pos=snap(p); press=o.pos;
        o.heads=kind==Kind::Line ? 0 : 1;
        if(umlNode(kind) || umlEdge(kind)) setupUml(o);
        if(o.connector()) anchor(o,true,p);
        if(o.drawing()) o.points.append(QPointF());
        if(kind==Kind::Marker) { o.width=18; o.stroke=QColor("#f3ad27"); }
        if(kind==Kind::Callout) { o.fill=QColor("#fff0c8"); o.stroke=QColor("#c28b22"); }
        if(kind==Kind::Frame) o.dashed=true;
        if(kind==Kind::Card) { o.width=1; o.size={16,16}; }
        tools.draft=std::move(o);
        updateDraft();
        return;
    }
    for(const auto &id : std::as_const(selected)) {
        auto *o=std::as_const(doc).find(id);
        if(!o || o->locked || o->drawing() || o->kind==Kind::Formula) continue;
        const auto near=[&](QPointF target){return QLineF(target,p).length()*transform().m11()<10;};
        if(o->connector() && near(o->pos)) handle=1;
        else if(o->connector() && near(o->pos+o->end)) handle=2;
        else if(o->kind==Kind::Card) {
            const auto corners=item(id)->mapToScene(o->box());
            for(int i=0;i<4;++i) if(near(corners[i])) {handle=3+i;break;}
        } else if(!o->connector() && near(item(id)->mapToScene(o->box().bottomRight()))) handle=3;
        if(!handle && umlEdge(o->kind)) beginUmlHandle(*o,*item(id),p,10/transform().m11());
        if(handle) { handleId=id; gesture=doc; return; }
    }
    const auto *visual=hit(p);
    if(visual && visual->data.kind==Kind::Cell && visual->mapFromScene(p).y()<30
            && !e->modifiers().testFlag(Qt::ShiftModifier)) {
        setSelection({visual->data.id});editCell(visual->data.id);return;
    }
    auto ids=(e->modifiers()&Qt::ShiftModifier) ? selected : QSet<QString>{};
    if(visual) {
        const auto id=visual->data.id;
        if(e->modifiers()&Qt::ShiftModifier && ids.contains(id)) {
            const auto old=selected;
            setSelection({id});
            ids.subtract(selected);
            selected=old;
        } else if(selected.contains(id)) ids=selected;
        else ids.insert(id);
        setSelection(ids);
        gesture=doc;
    } else {
        setSelection(ids);
        selecting=true;
        marquee={p,p};
    }
}
void CanvasManager::mouseMoveEvent(QMouseEvent *e) {
    lastMouse=mapToScene(e->pos());
    if(panning) {
        const auto delta=e->position()-pan;
        horizontalScrollBar()->setValue(horizontalScrollBar()->value()-qRound(delta.x()));
        verticalScrollBar()->setValue(verticalScrollBar()->value()-qRound(delta.y()));
        pan=e->position(); return;
    }
    if(tools.draft) { draftAt(lastMouse,e->modifiers()); viewport()->update(); return; }
    if(selecting) {
        marquee=QRectF(press,lastMouse).normalized();
        viewport()->update();
        return;
    }
    if(!gesture) {
        if(umlEdge(tools.active) && tools.attach) {
            const auto *node=umlTarget(lastMouse);
            umlHover=node?node->data.id:QString(); viewport()->update();
        }
        QGraphicsView::mouseMoveEvent(e); return;
    }
    if(!moved && QLineF(press,lastMouse).length()*transform().m11()<3) return;
    moved=true;
    if(handle) {
        auto *o=doc.find(handleId);
        const auto *original=std::as_const(*gesture).find(handleId);
        if(handle==1) {
            const auto end=original->pos+original->end;
            o->pos=angled(end,lastMouse,e->modifiers());
            o->end=end-o->pos;
            if(!(e->modifiers()&Qt::ShiftModifier)) anchor(*o,true,lastMouse); else o->from.clear();
        } else if(handle==2) {
            o->end=angled(o->pos,lastMouse,e->modifiers())-o->pos;
            if(!(e->modifiers()&Qt::ShiftModifier)) anchor(*o,false,lastMouse); else o->to.clear();
        } else if(handle==7) {
            const auto offset=snap(lastMouse)-press;
            if(umlHandleIndex==0) o->uml.labelOffset=original->uml.labelOffset+offset;
            else if(umlHandleIndex==1) o->uml.startOffset=original->uml.startOffset+offset;
            else o->uml.endOffset=original->uml.endOffset+offset;
        } else if(handle==8 || handle==9) {
            o->uml.manual=true;
            o->uml.waypoints=original->uml.manual && handle==8?original->uml.waypoints:
                original->routed.mid(1,qMax(0,original->routed.size()-2));
            if(handle==8 && umlHandleIndex<o->uml.waypoints.size()) {
                o->uml.waypoints[umlHandleIndex]=snap(lastMouse);
            } else if(handle==9) {
                QVector<QPointF> route=original->routed;
                if(umlHandleIndex>0 && umlHandleIndex<route.size()) {
                    auto &a=route[umlHandleIndex-1], &b=route[umlHandleIndex];
                    const auto next=snap(lastMouse);
                    if(qFuzzyCompare(a.x(),b.x())) {a.setX(next.x());b.setX(next.x());}
                    else {a.setY(next.y());b.setY(next.y());}
                    if(umlHandleIndex==1) route.prepend(original->pos);
                    if(umlHandleIndex==original->routed.size()-1) route.append(original->pos+original->end);
                    o->uml.waypoints=route.mid(1,qMax(0,route.size()-2));
                }
            }
        } else if(o->kind==Kind::Card) {
            QTransform rotation; rotation.rotate(original->angle);
            const auto local=rotation.inverted().map(snap(lastMouse)-original->pos);
            auto box=original->box();
            if(handle==3 || handle==6) box.setLeft(qMin(local.x(),box.right()-16));
            else box.setRight(qMax(local.x(),16.));
            if(handle==3 || handle==4) box.setTop(qMin(local.y(),box.bottom()-16));
            else box.setBottom(qMax(local.y(),16.));
            o->size=box.size();
            o->pos=original->pos+rotation.map(box.topLeft());
        } else {
            const auto local=item(handleId)->mapFromScene(snap(lastMouse));
            o->size=QSizeF(local.x(),local.y()).expandedTo({32,24});
            if(o->kind==Kind::Image) o->size.setHeight(o->size.width()*original->size.height()/original->size.width());
            fitText(*o);
        }
    } else {
        auto delta=lastMouse-press;
        guides.clear();
        const Object *primary=nullptr;
        for(const auto &o : std::as_const(gesture->objects))
            if(selected.contains(o.id) && !o.locked && !o.connector()) { primary=&o; break; }
        if(primary && doc.snap) delta=snap(primary->pos+delta)-primary->pos;
        if(primary && !doc.snap) {
            auto candidate=primary->box().translated(primary->pos+delta);
            qreal bestX=6/transform().m11(),bestY=bestX;
            qreal dx=0,dy=0;
            for(const auto &other : std::as_const(doc.objects)) {
                if(selected.contains(other.id) || other.connector()) continue;
                const auto b=other.box().translated(other.pos);
                if(QLineF(candidate.center(),b.center()).length()>900) continue;
                for(auto x : {candidate.left(),candidate.center().x(),candidate.right()})
                    for(auto target : {b.left(),b.center().x(),b.right()})
                        if(std::abs(target-x)<bestX) { bestX=std::abs(target-x); dx=target-x; }
                for(auto y : {candidate.top(),candidate.center().y(),candidate.bottom()})
                    for(auto target : {b.top(),b.center().y(),b.bottom()})
                        if(std::abs(target-y)<bestY) { bestY=std::abs(target-y); dy=target-y; }
            }
            delta+=QPointF(dx,dy);
            const auto visible=mapToScene(viewport()->rect()).boundingRect();
            candidate.translate(dx,dy);
            if(bestX<6/transform().m11()) {
                for(const auto &other : std::as_const(doc.objects)) {
                    if(selected.contains(other.id) || other.connector()) continue;
                    const auto b=other.box().translated(other.pos);
                    if(QLineF(candidate.center(),b.center()).length()>900) continue;
                    for(auto x : {candidate.left(),candidate.center().x(),candidate.right()})
                        if(std::abs(x-b.left())<.01 || std::abs(x-b.center().x())<.01 || std::abs(x-b.right())<.01)
                            guides.append({x,visible.top(),x,visible.bottom()});
                }
            }
            if(bestY<6/transform().m11()) {
                for(const auto &other : std::as_const(doc.objects)) {
                    if(selected.contains(other.id) || other.connector()) continue;
                    const auto b=other.box().translated(other.pos);
                    if(QLineF(candidate.center(),b.center()).length()>900) continue;
                    for(auto y : {candidate.top(),candidate.center().y(),candidate.bottom()})
                        if(std::abs(y-b.top())<.01 || std::abs(y-b.center().y())<.01 || std::abs(y-b.bottom())<.01)
                            guides.append({visible.left(),y,visible.right(),y});
                }
            }
        }
        for(qsizetype i=0;i<doc.objects.size();++i) {
            auto &o=doc.objects[i];
            if(!selected.contains(o.id) || o.locked) continue;
            const auto &old=std::as_const(gesture->objects)[i];
            o.pos=old.pos+delta;
            if(o.connector()) {
                o.end=old.end;
                if(umlEdge(o.kind) && o.uml.manual) {
                    o.uml.waypoints=old.uml.waypoints;
                    for(auto &point:o.uml.waypoints) point+=delta;
                }
            }
        }
    }
    sync();
}
void CanvasManager::mouseReleaseEvent(QMouseEvent *e) {
    if(panning) {
        panning=false;
        viewport()->setCursor(space?Qt::OpenHandCursor:tools.active==Kind::Select?Qt::ArrowCursor:Qt::CrossCursor);
        return;
    }
    if(e->button()!=Qt::LeftButton) { QGraphicsView::mouseReleaseEvent(e); return; }
    if(tools.draft && umlEdge(tools.draft->kind) && QLineF(press,mapToScene(e->pos())).length()*transform().m11()>8) {
        draftAt(mapToScene(e->pos()),e->modifiers());
        const auto edge=*tools.draft;
        if(!edge.end.isNull()) {choose(Kind::Select);add(edge);}
        return;
    }
    if(tools.draft && !tools.draft->connector()) {
        const auto point=mapToScene(e->pos());
        if(tools.draft->kind==Kind::Card || QLineF(press,point).length()>5) draftAt(point,e->modifiers());
        auto o=*tools.draft;
        choose(Kind::Select);
        if(o.drawing() && o.points.size()<2) o.points.append({1,1});
        add(std::move(o));
        return;
    }
    if(selecting) {
        auto ids=selected;
        for(auto *i : world.items(marquee,Qt::IntersectsItemShape))
            if(auto *v=dynamic_cast<CanvasObject *>(i)) ids.insert(v->data.id);
        selecting=false; setSelection(ids);
        return;
    }
    if(gesture) {
        auto before=std::move(*gesture);
        gesture.reset();
        guides.clear();
        if(moved) commit(std::move(before),handle>=3?"Zmień rozmiar":"Przesuń");
        handle=0;
        return;
    }
    QGraphicsView::mouseReleaseEvent(e);
}
void CanvasManager::mouseDoubleClickEvent(QMouseEvent *e) {
    if(tools.active!=Kind::Select || editing() || e->button()!=Qt::LeftButton) { QGraphicsView::mouseDoubleClickEvent(e); return; }
    gesture.reset(); selecting=false;
    const auto p=mapToScene(e->pos());
    if(auto *v=hit(p)) {
        if(auto *node=dynamic_cast<UmlNodeItem*>(v)) editUml(node->data,node->compartment(node->mapFromScene(p)));
        else edit(v->data.id);
    }
    else {
        Object o; o.pos=snap(p); o.fill=Qt::transparent;
        add(std::move(o),true);
    }
}
void CanvasManager::edit(const QString &id) {
    auto *o=doc.find(id);
    if(!o || o->locked || o->drawing()) return;
    if(umlNode(o->kind) || umlEdge(o->kind)) {editUml(*o);return;}
    if(o->kind==Kind::Cell) { editCell(id); return; }
    if(o->kind==Kind::Card) { cardProperties(*o); return; }
    if(o->connector() || o->kind==Kind::Image || o->kind==Kind::Code || o->kind==Kind::Formula) {
        const auto kind=o->kind;
        QDialog dialog(this);
        dialog.setWindowTitle(kindName(kind));
        QVBoxLayout layout(&dialog);
        QComboBox language;
        QPlainTextEdit content(o->label);
        if(kind==Kind::Code) {
            language.addItems({"C++","Python","JavaScript","Tekst"});
            language.setCurrentText(o->language);
            layout.addWidget(&language);
        }
        if(kind==Kind::Formula) layout.addWidget(new QLabel(R"(Przykład: x^{2} + \frac{a}{b} + \sqrt{c} \leq \infty)"));
        if(kind==Kind::Image || o->connector()) content.setPlaceholderText("Podpis");
        layout.addWidget(&content);
        QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
        layout.addWidget(&buttons);
        connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
        connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        dialog.resize(480,240);
        if(dialog.exec()!=QDialog::Accepted) return;
        const auto before=doc;
        o=doc.find(id);
        if(!o) return;
        o->label=content.toPlainText();
        if(kind==Kind::Code) {
            o->language=language.currentText();
            o->html=codeHtml(o->label,o->language);
        }
        fitText(*o);
        commit(before,"Edytuj treść");
        return;
    }
    auto *input=new InlineEditor;
    editor=input;
    input->paste=[this](bool rich){paste(rich);};
    edited=id;
    auto *visual=item(id);
    visual->editing=true; visual->update();
    const auto text=textDocument(*o);
    editor->document()->setDefaultFont(text->defaultFont());
    editor->document()->setDefaultStyleSheet(text->defaultStyleSheet());
    editor->setDefaultTextColor(dark && !o->fill.alpha() && o->flowing() ? QColor("#dce4f7") : o->ink);
    editor->setHtml(o->html);
    if(o->html.isEmpty()) editor->setPlainText({});
    editor->setTextWidth(o->size.width()*labelWidthFactor(o->kind));
    editor->document()->setDocumentMargin(8);
    restoreHeadingIds(*editor->document(),*o);
    editor->setTextInteractionFlags(Qt::TextEditorInteraction);
    editor->setRotation(o->angle);
    const auto inset=o->flowing() ? QPointF() : labelPosition(*o,editor->document()->size().height());
    editor->setPos(visual->mapToScene(inset));
    editor->setZValue(1e9);
    world.addItem(editor);
    setFocus();
    editor->setFocus();
    auto cursor=editor->textCursor();
    if(o->kind==Kind::Table) {
        cursor.movePosition(QTextCursor::Start);
        if(!cursor.currentTable()) cursor.movePosition(QTextCursor::NextCharacter);
    } else cursor.movePosition(QTextCursor::End);
    editor->setTextCursor(cursor);
    connect(editor->document(),&QTextDocument::contentsChanged,this,[this]{captureHeadingIds(*editor->document()); formatBar(); emit editPending();});
    formatBar();
}
void CanvasManager::formatBar() {
    if(!editor) return;
    if(!format) {
        auto *bar=new QFrame(viewport());
        bar->setObjectName("floating");
        auto *row=new QHBoxLayout(bar);
        row->setContentsMargins(5,4,5,4); row->setSpacing(2);
        auto button=[&](QString label,QString tip,std::function<void(QTextCursor &)> action) {
            auto *b=new QToolButton(bar);
            b->setText(label); b->setToolTip(tip); b->setFocusPolicy(Qt::NoFocus);
            row->addWidget(b);
            connect(b,&QToolButton::clicked,this,[this,action]{
                if(!editor) return;
                auto cursor=editor->textCursor();
                action(cursor);
                editor->setTextCursor(cursor);
                editor->setFocus();
            });
        };
        button("B","Pogrubienie",[](auto &c){ QTextCharFormat f; f.setFontWeight(c.charFormat().fontWeight()>QFont::Normal?QFont::Normal:QFont::Bold); c.mergeCharFormat(f); });
        button("I","Kursywa",[](auto &c){ QTextCharFormat f; f.setFontItalic(!c.charFormat().fontItalic()); c.mergeCharFormat(f); });
        button("U","Podkreślenie",[](auto &c){ QTextCharFormat f; f.setFontUnderline(!c.charFormat().fontUnderline()); c.mergeCharFormat(f); });
        button("Aa","Rozmiar czcionki",[this](auto &c){ bool ok; const auto size=QInputDialog::getInt(this,"Czcionka","Rozmiar w punktach",12,6,144,1,&ok); if(ok){QTextCharFormat f; f.setFontPointSize(size); c.mergeCharFormat(f);} });
        for(int level=1;level<=3;++level)
            button(QString("H%1").arg(level),QString("Nagłówek %1").arg(level),[level](auto &c){
                applyHeadingLevel(c,c.blockFormat().headingLevel()==level?0:level);
            });
        button("•","Lista punktowana",[](auto &c){c.createList(QTextListFormat::ListDisc);});
        button("1.","Lista numerowana",[](auto &c){c.createList(QTextListFormat::ListDecimal);});
        button("A","Kolor tekstu",[this](auto &c){const auto color=QColorDialog::getColor(c.charFormat().foreground().color(),this); if(color.isValid()){QTextCharFormat f; f.setForeground(color); c.mergeCharFormat(f);} });
        button("▰","Podświetlenie",[](auto &c){QTextCharFormat f; f.setBackground(c.charFormat().background().color()==QColor("#ffe69d")?QColor(Qt::transparent):QColor("#ffe69d")); c.mergeCharFormat(f);});
        button("Ω","Wstaw symbol",[this](auto &c){bool ok; const auto symbol=QInputDialog::getItem(this,"Symbole","Symbol",{"α","β","π","√","∑","∫","∞","≤","≥","≠","∈","⇒","±","×"},0,false,&ok); if(ok)c.insertText(symbol);});
        const auto *object=std::as_const(doc).find(edited);
        if(object && object->kind==Kind::Table) {
            button("+W","Dodaj wiersz",[](auto &c){if(auto *t=c.currentTable()) t->appendRows(1);});
            button("+K","Dodaj kolumnę",[](auto &c){if(auto *t=c.currentTable()) t->appendColumns(1);});
        }
        button("✓","Zakończ edycję",[this](auto &){QTimer::singleShot(0,this,&CanvasManager::finishEdit);});
        format=bar;
        format->adjustSize();
    }
    const auto point=mapFromScene(editor->scenePos());
    format->move(qBound(4,point.x(),qMax(4,viewport()->width()-format->width()-4)),qMax(4,point.y()-format->height()-8));
    format->show();
    format->raise();
}
void CanvasManager::checkpointEdit() {
    if(!editor) return;
    auto *o=doc.find(edited);
    if(!o) return;
    const auto html=editor->document()->isEmpty() ? QString() : editor->document()->toHtml();
    if(o->html==html) return;
    const auto ids=captureHeadingIds(*editor->document());
    const auto before=doc;
    o->html=html; o->headingIds=ids;
    fitText(*o);
    if(!o->flowing()) {
        const auto height=editor->document()->size().height();
        const auto factor=o->kind==Kind::Diamond || o->kind==Kind::Triangle ? .42 : o->kind==Kind::Ellipse ? .6 : 1.;
        o->size.setHeight(qMax(o->size.height(),height/factor+8));
    }
    commit(before,"Edytuj tekst");
}
void CanvasManager::finishEdit() {
    if(cellProxy) {
        auto *proxy=std::exchange(cellProxy,nullptr);
        cellEditor=nullptr; cellId.clear();
        world.removeItem(proxy);
        proxy->deleteLater();
    }
    if(!editor) return;
    checkpointEdit();
    auto *visual=item(edited);
    auto *input=editor;
    editor=nullptr; edited.clear();
    delete input;
    delete format; format=nullptr;
    if(visual) { visual->editing=false; visual->update(); }
}
void CanvasManager::addImage(QImage image,QPointF at) {
    if(image.isNull()) return;
    const auto position=snap(at);
    const auto encode=[position](QImage source) -> std::optional<Object> {
        constexpr qsizetype maxAsset=64*1024*1024;
        if(source.sizeInBytes()>2*maxAsset)
            source=source.scaled(5000,5000,Qt::KeepAspectRatio,Qt::SmoothTransformation);
        Object o;
        o.kind=Kind::Image;
        o.pos=position;
        o.image=std::move(source);
        o.size=o.image.size();
        if(o.size.width()>640 || o.size.height()>480) o.size.scale({640,480},Qt::KeepAspectRatio);
        QBuffer buffer(&o.asset);
        buffer.open(QIODevice::WriteOnly);
        if(!o.image.save(&buffer,"PNG") || o.asset.size()>maxAsset) return {};
        return o;
    };
    if(image.sizeInBytes()<4*1024*1024) {
        if(auto object=encode(std::move(image))) add(std::move(*object));
        else emit status("Nie udało się zakodować obrazu");
        return;
    }
    const auto revision=generation;
    auto *watcher=new QFutureWatcher<std::optional<Object>>(this);
    connect(watcher,&QFutureWatcher<std::optional<Object>>::finished,this,[this,watcher,revision]{
        auto result=watcher->result();
        watcher->deleteLater();
        if(revision!=generation) return;
        if(result) {
            finishEdit();
            add(std::move(*result));
        } else emit status("Obraz przekracza limit rozmiaru lub nie można go zakodować");
    });
    watcher->setFuture(QtConcurrent::run(encode,std::move(image)));
}
void CanvasManager::importFiles(const QList<QUrl> &urls,QPointF position) {
    if(urls.isEmpty()) return;
    auto *watcher=new QFutureWatcher<QVector<Object>>(this);
    const auto revision=generation;
    connect(watcher,&QFutureWatcher<QVector<Object>>::finished,this,[this,watcher,revision,position]{
        const auto result=watcher->result();
        watcher->deleteLater();
        if(revision!=generation) return;
        if(result.isEmpty()) { emit status("Nie udało się wczytać obrazów"); return; }
        finishEdit();
        const auto before=doc;
        qreal offset=0,z=0;
        for(const auto &o : std::as_const(doc.objects)) z=qMax(z,o.z+1);
        QSet<QString> ids;
        for(auto object : result) {
            object.pos=snap(position+QPointF(offset,offset));
            object.z=z++;
            offset+=24;
            ids.insert(object.id);
            doc.objects.append(std::move(object));
        }
        setSelection(ids);
        commit(before,"Importuj obrazy");
    });
    watcher->setFuture(QtConcurrent::run([urls]{
        QVector<Object> images;
        for(const auto &url : urls) {
            QFile file(url.toLocalFile());
            if(!url.isLocalFile() || !file.open(QIODevice::ReadOnly) || file.size()>64*1024*1024) continue;
            const auto suffix=QFileInfo(file.fileName()).suffix().toLower();
            if(!QStringList{"png","jpg","jpeg","webp","svg"}.contains(suffix)) continue;
            Object image; image.kind=Kind::Image; image.asset=file.readAll();
            if(!StorageManager::readImage(image)) continue;
            if(image.size.width()>640 || image.size.height()>480) image.size.scale({640,480},Qt::KeepAspectRatio);
            images.append(std::move(image));
        }
        return images;
    }));
}
void CanvasManager::copy() {
    if(editor) { QApplication::clipboard()->setText(editor->textCursor().selectedText()); return; }
    DocumentManager subset;
    for(const auto &o : std::as_const(doc.objects)) if(selected.contains(o.id) || (umlEdge(o.kind) && selected.contains(o.from) && selected.contains(o.to))) subset.objects.append(o);
    if(subset.objects.isEmpty()) return;
    auto *mime=new QMimeData;
    mime->setData(objectMime,StorageManager::encode(subset));
    QApplication::clipboard()->setMimeData(mime);
}
void CanvasManager::paste(bool rich) {
    const auto *mime=QApplication::clipboard()->mimeData();
    if(!mime) return;
    if(mime->hasImage()) {
        const auto image=QApplication::clipboard()->image();
        const auto at=editor ? editor->sceneBoundingRect().bottomLeft()+QPointF(0,20) : insertion();
        finishEdit();
        addImage(image,at); return;
    }
    if(editor) {
        auto cursor=editor->textCursor();
        if(rich && mime->hasHtml()) {
            cursor.insertHtml(cleanClipboardHtml(mime->html()));
        } else if(mime->hasText()) cursor.insertText(mime->text());
        editor->setTextCursor(cursor);
        return;
    }
    if(mime->hasFormat(objectMime)) {
        const auto source=StorageManager::decode(mime->data(objectMime));
        if(!source || source->objects.isEmpty()) return;
        const auto before=doc;
        auto objects=SelectionManager::clone(source->objects,insertion()-source->objects.first().pos);
        QSet<QString> ids;
        for(auto &o : objects) { ids.insert(o.id); doc.objects.append(o); }
        setSelection(ids); commit(before,"Wklej obiekty"); return;
    }
    if(mime->hasUrls()) {
        QList<QUrl> images;
        for(const auto &url : mime->urls())
            if(url.isLocalFile() && QStringList{"png","jpg","jpeg","webp","svg"}.contains(QFileInfo(url.toLocalFile()).suffix().toLower())) images.append(url);
        if(!images.isEmpty()) { importFiles(images,insertion()); return; }
    }
    if(mime->hasText() || (rich && mime->hasHtml())) {
        Object o; o.pos=snap(insertion()); o.fill=Qt::transparent;
        o.html=rich && mime->hasHtml()?cleanClipboardHtml(mime->html()):Qt::convertFromPlainText(mime->text());
        add(std::move(o));
    }
}
void CanvasManager::operate(int action) {
    finishEdit();
    if(selected.isEmpty()) return;
    const auto before=doc;
    if(action==0) {
        erase_if(doc.objects,[this](const Object &o){return selected.contains(o.id);});
        for(auto &o : doc.objects) {
            if(selected.contains(o.from)) o.from.clear();
            if(selected.contains(o.to)) o.to.clear();
        }
        selected.clear();
    } else if(action==1) {
        QVector<Object> objects;
        for(const auto &o : std::as_const(doc.objects)) if(selected.contains(o.id) || (umlEdge(o.kind) && selected.contains(o.from) && selected.contains(o.to))) objects.append(o);
        selected.clear();
        for(auto &o : SelectionManager::clone(objects,{24,24})) { selected.insert(o.id); doc.objects.append(o); }
    } else if(action>=10) SelectionManager::align(doc,selected,action-10);
    else {
        const QString group=uid();
        qreal low=0,high=0;
        for(const auto &o : std::as_const(doc.objects)) { low=qMin(low,o.z); high=qMax(high,o.z); }
        for(auto &o : doc.objects) if(selected.contains(o.id)) {
            switch(action) {
            case 2: o.group=group; break;
            case 3: o.group.clear(); break;
            case 4: o.locked=!o.locked; break;
            case 5: o.z+=high-low+1; break;
            case 6: o.z-=high-low+1; break;
            }
        }
    }
    static const QStringList labels={"Usuń obiekty","Duplikuj","Grupuj","Rozgrupuj","Zmień blokadę","Przenieś do przodu","Przenieś do tyłu"};
    commit(before,labels.value(action,"Wyrównaj obiekty"));
}
void CanvasManager::stepLayer(bool higher) {
    finishEdit();
    QVector<Object*> order;
    for(auto &o:doc.objects) order.append(&o);
    std::stable_sort(order.begin(),order.end(),[](auto *a,auto *b){return a->z<b->z;});
    const auto before=doc;
    bool changed=false;
    for(int i=1;i<order.size();++i) {
        const int from=higher?order.size()-1-i:i;
        const int to=from+(higher?1:-1);
        if(selected.contains(order[from]->id) && !selected.contains(order[to]->id)) {
            std::swap(order[from],order[to]);
            changed=true;
        }
    }
    if(!changed) return;
    // The document snapshot shares storage until its first mutation.
    QStringList ids;
    for(const auto *o:std::as_const(order)) ids.append(o->id);
    // Drop pointers before detaching the document from the undo snapshot.
    order.clear();
    QHash<QString,int> ranks;
    for(int i=0;i<ids.size();++i) ranks.insert(ids[i],i);
    for(auto &object:doc.objects) object.z=ranks.value(object.id);
    commit(before,higher?"Przenieś wyżej":"Przenieś niżej");
}

void CanvasManager::cardProperties(Object value) {
    if(value.locked) { emit status("Odblokuj okienko, aby zmienić właściwości."); return; }
    const auto original=value;
    QDialog dialog(this);
    dialog.setWindowTitle("Właściwości okienka");
    QFormLayout form(&dialog);
    auto render=[&]{
        if(auto *visual=item(value.id)) visual->updateObject(value);
        viewport()->update();
    };
    QComboBox preset;
    preset.addItems({"Neutralny","Niebieski","Zielony","Bursztynowy","Fioletowy"});
    preset.setCurrentIndex(value.card.preset);
    form.addRow("Styl",&preset);
    auto addColor=[&](QString label,QColor CardStyle::*field,bool background) {
        auto *row=new QWidget;
        auto *layout=new QHBoxLayout(row);
        layout->setContentsMargins(0,0,0,0);
        auto *pick=new QPushButton;
        auto *reset=new QToolButton; reset->setText("Ze stylu");
        layout->addWidget(pick,1); layout->addWidget(reset);
        form.addRow(label,row);
        auto fallback=[&,background]{
            const auto colors=cardPalette(value.card.preset,dark);
            return background?colors.fill:colors.border;
        };
        auto refresh=[&,pick,field,fallback]{
            const auto color=value.card.*field;
            pick->setText(color.isValid()?color.name(QColor::HexArgb):fallback().name());
        };
        connect(&preset,&QComboBox::currentIndexChanged,row,refresh);
        connect(reset,&QToolButton::clicked,row,[&,field,refresh]{value.card.*field=QColor();refresh();render();});
        connect(pick,&QPushButton::clicked,row,[&,field,fallback,refresh]{
            const auto old=value.card.*field;
            QColorDialog picker(old.isValid()?old:fallback(),&dialog);
            picker.setOption(QColorDialog::ShowAlphaChannel);
            connect(&picker,&QColorDialog::currentColorChanged,&dialog,[&,field](const QColor &next){
                if(next.isValid()) {value.card.*field=next;render();}
            });
            value.card.*field=picker.exec()==QDialog::Accepted?picker.selectedColor():old;
            refresh();render();
        });
        refresh();
    };
    connect(&preset,&QComboBox::currentIndexChanged,&dialog,[&](int index){
        value.card.preset=index; value.card.fill=QColor(); value.card.border=QColor(); render();
    });
    addColor("Tło",&CardStyle::fill,true);
    addColor("Obramowanie",&CardStyle::border,false);
    auto slider=[&](QString label,int low,int high,int current,std::function<void(int)> update) {
        auto *line=new QWidget;
        auto *row=new QHBoxLayout(line); row->setContentsMargins(0,0,0,0);
        auto *control=new QSlider(Qt::Horizontal);
        control->setAccessibleName(label); control->setRange(low,high); control->setValue(current);
        auto *number=new QLabel(QString::number(current)); number->setMinimumWidth(30);
        row->addWidget(control,1); row->addWidget(number);
        form.addRow(label,line);
        connect(control,&QSlider::valueChanged,&dialog,[&,number,update](int n){
            number->setText(QString::number(n)); update(n); render();
        });
    };
    slider("Obramowanie (× 0,1)",5,100,qRound(value.width*10),[&](int n){value.width=n/10.;});
    slider("Zaokrąglenie",0,80,qRound(value.card.radius),[&](int n){value.card.radius=n;});
    slider("Krycie (%)",0,100,qRound(value.card.opacity*100),[&](int n){value.card.opacity=n/100.;});
    QCheckBox shadow("Pokaż cień");
    shadow.setChecked(value.card.shadowEnabled); form.addRow(&shadow);
    connect(&shadow,&QCheckBox::toggled,&dialog,[&](bool on){value.card.shadowEnabled=on;render();});
    slider("Siła cienia (%)",0,100,qRound(value.card.shadow*100),[&](int n){value.card.shadow=n/100.;});
    slider("Margines wewnętrzny",0,100,qRound(value.card.padding),[&](int n){
        const auto delta=n-original.card.padding;
        value.card.padding=n;
        value.size=(original.size+QSizeF(2*delta,2*delta)).expandedTo({16,16});
        QTransform rotation; rotation.rotate(value.angle);
        const auto growth=value.size-original.size;
        value.pos=original.pos-rotation.map(QPointF(growth.width()/2,growth.height()/2));
    });
    QCheckBox linked("Powiąż okienko z obiektami wewnątrz");
    linked.setChecked(!value.card.members.isEmpty()); form.addRow(&linked);
    QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    form.addRow(&buttons);
    connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    dialog.resize(360,dialog.sizeHint().height());
    dialog.move(mapToGlobal(QPoint(12,65)));
    if(dialog.exec()!=QDialog::Accepted) {
        if(auto *visual=item(value.id)) visual->updateObject(original);
        return;
    }
    if(!linked.isChecked()) value.card.members.clear();
    else if(original.card.members.isEmpty()) {
        const auto *visual=item(value.id);
        QPainterPath bounds; bounds.addPolygon(visual->mapToScene(value.box()));
        for(const auto &o:std::as_const(doc.objects)) {
            if(o.kind!=Kind::Card && bounds.contains(item(o.id)->sceneBoundingRect()))
                value.card.members.append(o.id);
        }
    }
    if(value.card==original.card && value.width==original.width && value.size==original.size) return;
    const auto before=doc;
    if(auto *o=doc.find(value.id)) {
        *o=value;
        setSelection({value.id});
        commit(before,"Zmień właściwości okienka");
    }
}

void CanvasManager::properties() {
    finishEdit();
    if(selected.isEmpty()) return;
    const auto *original=std::as_const(doc).find(*selected.cbegin());
    if(!original) return;
    auto value=*original;
    if(umlNode(value.kind) || umlEdge(value.kind)) {editUml(value);return;}
    if(value.kind==Kind::Card) {cardProperties(value);return;}
    QDialog dialog(this);
    dialog.setWindowTitle("Właściwości obiektu");
    QFormLayout form(&dialog);
    const auto initial=value;
    auto previewChanges=[&]{
        if(auto *visual=item(value.id)) visual->updateObject(value);
        viewport()->update();
    };
    auto color=[&](QString title,QColor &current) {
        auto *button=new QPushButton(current.name(),&dialog);
        form.addRow(title,button);
        connect(button,&QPushButton::clicked,&dialog,[&,button]{
            const auto old=current;
            QColorDialog picker(current,&dialog);
            picker.setOption(QColorDialog::ShowAlphaChannel);
            connect(&picker,&QColorDialog::currentColorChanged,&dialog,[&](const QColor &next){
                if(next.isValid()) {current=next;previewChanges();}
            });
            current=picker.exec()==QDialog::Accepted?picker.selectedColor():old;
            button->setText(current.name(QColor::HexArgb)); previewChanges();
        });
    };
    if(value.connector() || value.drawing() || (!value.flowing() && value.kind!=Kind::Image)) color("Obrys",value.stroke);
    if(!value.connector() && !value.drawing() && value.kind!=Kind::Image && value.kind!=Kind::Frame && value.kind!=Kind::Code) color("Wypełnienie",value.fill);
    if(!value.drawing()) color("Tekst",value.ink);
    QDoubleSpinBox width,angle;
    QCheckBox dashed("Przerywana");
    QComboBox heads,route;
    if(value.connector() || value.drawing() || (!value.flowing() && value.kind!=Kind::Image)) {
        width.setRange(.5,60); width.setValue(value.width); form.addRow("Grubość", &width);
        dashed.setChecked(value.dashed); form.addRow(&dashed);
    }
    if(value.connector()) {
        heads.addItems({"Bez grotów","Jeden grot","Dwa groty"}); heads.setCurrentIndex(value.heads);
        route.addItems({"Prosta","Łamana","Zakrzywiona"}); route.setCurrentIndex(value.route);
        form.addRow("Groty",&heads); form.addRow("Przebieg",&route);
    } else if(!value.drawing()) {
        angle.setRange(-360,360); angle.setValue(value.angle); angle.setSuffix("°");
        form.addRow("Obrót",&angle);
    }
    QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    form.addRow(&buttons);
    connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    connect(&width,&QDoubleSpinBox::valueChanged,&dialog,[&](double v){value.width=v;previewChanges();});
    connect(&angle,&QDoubleSpinBox::valueChanged,&dialog,[&](double v){if(!value.locked) value.angle=v;previewChanges();});
    connect(&dashed,&QCheckBox::toggled,&dialog,[&](bool v){value.dashed=v;previewChanges();});
    connect(&heads,&QComboBox::currentIndexChanged,&dialog,[&](int v){value.heads=v;previewChanges();});
    connect(&route,&QComboBox::currentIndexChanged,&dialog,[&](int v){value.route=v;previewChanges();});
    if(dialog.exec()!=QDialog::Accepted) {
        if(auto *visual=item(value.id)) visual->updateObject(initial);
        return;
    }
    const auto before=doc;
    if(auto *o=doc.find(value.id)) {
        value.width=width.minimum()==.5?width.value():value.width;
        value.dashed=dashed.isChecked();
        if(value.connector()) { value.heads=heads.currentIndex(); value.route=route.currentIndex(); }
        else if(!value.drawing() && !value.locked) value.angle=angle.value();
        *o=value;
        commit(before,"Zmień właściwości");
    }
}
void CanvasManager::keyPressEvent(QKeyEvent *e) {
    if(cellEditor && e->key()!=Qt::Key_Escape) { QGraphicsView::keyPressEvent(e); return; }
    if(e->key()==Qt::Key_Escape) { if(editing()) finishEdit(); else choose(Kind::Select); return; }
    if(editor) {
        if(e->key()==Qt::Key_Return && e->modifiers()&Qt::ControlModifier) { finishEdit(); return; }
        QGraphicsView::keyPressEvent(e);
        formatBar();
        return;
    }
    if(e->key()==Qt::Key_Space && !e->isAutoRepeat()) { space=true; viewport()->setCursor(Qt::OpenHandCursor); return; }
    if(e->matches(QKeySequence::Paste)) { paste(); return; }
    if(e->keyCombination()==ShortcutManager::command(Qt::Key_V,true)[0]) { paste(true); return; }
    if(e->matches(QKeySequence::Copy)) { copy(); return; }
    if(e->key()==Qt::Key_Delete || e->key()==Qt::Key_Backspace) { operate(0); return; }
    if(e->keyCombination()==ShortcutManager::command(Qt::Key_D)[0]) { operate(1); return; }
    if(e->keyCombination()==ShortcutManager::command(Qt::Key_G)[0]) { operate(2); return; }
    if(e->keyCombination()==ShortcutManager::command(Qt::Key_G,true)[0]) { operate(3); return; }
    if(e->matches(QKeySequence::Undo)) { history.undo(); return; }
    if(e->matches(QKeySequence::Redo) || e->keyCombination()==ShortcutManager::command(Qt::Key_Z,true)[0]) { history.redo(); return; }
    if(e->modifiers()==Qt::NoModifier) if(const auto kind=ShortcutManager::tool(e->key())) { choose(*kind); return; }
    QGraphicsView::keyPressEvent(e);
}
void CanvasManager::keyReleaseEvent(QKeyEvent *e) {
    if(e->key()==Qt::Key_Space && !e->isAutoRepeat()) {
        space=false;
        if(!panning) viewport()->setCursor(tools.active==Kind::Select?Qt::ArrowCursor:Qt::CrossCursor);
    }
    QGraphicsView::keyReleaseEvent(e);
}
void CanvasManager::focusOutEvent(QFocusEvent *e) {
    space=false;
    QGraphicsView::focusOutEvent(e);
}
void CanvasManager::wheelEvent(QWheelEvent *e) {
    if(e->modifiers()&Qt::ControlModifier) { zoom(std::pow(1.0015,e->angleDelta().y())); e->accept(); }
    else QGraphicsView::wheelEvent(e);
    formatBar();
}
void CanvasManager::dragEnterEvent(QDragEnterEvent *e) { if(e->mimeData()->hasUrls()) e->acceptProposedAction(); }
void CanvasManager::dragMoveEvent(QDragMoveEvent *e) { if(e->mimeData()->hasUrls()) e->acceptProposedAction(); }
void CanvasManager::dropEvent(QDropEvent *e) {
    if(!e->mimeData()->hasUrls()) return;
    importFiles(e->mimeData()->urls(),mapToScene(e->position().toPoint()));
    e->acceptProposedAction();
}
void CanvasManager::contextMenuEvent(QContextMenuEvent *e) {
    if(cellEditor) { QGraphicsView::contextMenuEvent(e); return; }
    if(editor) return;
    if(auto *v=hit(mapToScene(e->pos())); v && !selected.contains(v->data.id)) setSelection({v->data.id});
    QMenu menu(this); ThemeManager::animateMenu(&menu);
    auto addAction=[&](QString title,int action){ menu.addAction(title,this,[this,action]{operate(action);}); };
    if(!selected.isEmpty()) {
        const auto hovered=hit(mapToScene(e->pos()));
        const auto id=hovered?hovered->data.id:*selected.cbegin();
        if(const auto *o=std::as_const(doc).find(id); o && o->kind==Kind::Card)
            menu.addAction("Właściwości okienka",this,[this,id]{if(const auto *card=std::as_const(doc).find(id)) cardProperties(*card);});
        else if(const auto *o=std::as_const(doc).find(id); o && (umlEdge(o->kind) || umlNode(o->kind))) {
            menu.addAction("Właściwości UML",this,[this,id]{if(const auto *current=std::as_const(doc).find(id)) editUml(*current);});
            if(umlEdge(o->kind)) {
                auto *route=menu.addMenu("Przebieg relacji");
                const auto point=mapToScene(e->pos());
                const QStringList commands={"Automatyczna trasa","Ręczna trasa","Resetuj przebieg strzałki",
                    "Odłącz początek","Odłącz koniec","Odwróć relację","Dodaj punkt pośredni","Usuń najbliższy punkt pośredni"};
                for(int i=0;i<commands.size();++i) route->addAction(commands[i],this,[this,id,i,point]{changeUmlRoute(id,i,point);});
            }
        } else menu.addAction("Właściwości",this,&CanvasManager::properties);
        menu.addAction("Utwórz okienko wokół zaznaczenia",this,[this]{
            surroundSelection(QSettings().value("card/defaultPadding",defaultCardPadding).toInt());
        });
        auto *surround=menu.addMenu("Margines okienka");
        for(const auto &[label,padding]:std::initializer_list<std::pair<const char*,int>>{{"Mały",10},{"Średni",20},{"Duży",36}}) {
            surround->addAction(QString("Margines: %1").arg(label),this,[this,padding]{
                QSettings().setValue("card/defaultPadding",padding); surroundSelection(padding);
            });
        }

        menu.addAction("Edytuj treść lub podpis",this,[this]{edit(*selected.cbegin());});
        menu.addSeparator();
        menu.addAction("Kopiuj",this,&CanvasManager::copy);
        addAction("Duplikuj",1); addAction("Grupuj",2); addAction("Rozgrupuj",3);
        if(selected.size()==1) {
            const auto id=*selected.cbegin();
            if(const auto *o=std::as_const(doc).find(id); o && o->kind==Kind::Frame) {
                menu.addAction("Grupuj zawartość ramki",this,[this,id]{
                    const auto *frame=item(id);
                    if(!frame) return;
                    const auto border=frame->mapToScene(frame->data.box()).boundingRect();
                    auto ids=selected;
                    for(auto *visual : std::as_const(visuals))
                        if(border.contains(visual->sceneBoundingRect())) ids.insert(visual->data.id);
                    setSelection(ids);
                    operate(2);
                });
            }
        }
        addAction("Przełącz blokadę",4); addAction("Przenieś na wierzch",5);
        menu.addAction("Przenieś wyżej",this,[this]{stepLayer(true);});
        menu.addAction("Przenieś niżej",this,[this]{stepLayer(false);});
        addAction("Przenieś na spód",6);
        const QStringList labels={"Do lewej","Do góry","Do prawej","Do dołu","Środki w poziomie","Środki w pionie","Rozłóż poziomo","Rozłóż pionowo"};
        auto *alignment=menu.addMenu("Wyrównaj i rozłóż");
        for(int i=0;i<labels.size();++i) alignment->addAction(labels[i],this,[this,i]{operate(10+i);});
        addAction("Usuń",0);
    }
    menu.addAction("Wklej",this,[this]{paste();});
    menu.addAction("Wklej z formatowaniem",this,[this]{paste(true);});
    menu.exec(e->globalPos());
}

void CanvasManager::stopCells() {
    independent.stop();
    kernel.stop();
}
void CanvasManager::editCell(QString id) {
    finishEdit();
    auto *o=doc.find(id);
    if(!o || o->locked) return;
    cellId=id;
    cellEditor=new CellEditor(*o);
    cellEditor->setDark(dark);
    cellEditor->setFixedWidth(qRound(o->size.width()));
    cellProxy=world.addWidget(cellEditor);
    cellProxy->setPos(o->pos);
    cellProxy->setRotation(o->angle);
    cellProxy->setZValue(1e9);
    cellProxy->setFocus();
    cellEditor->focusSource();
    connect(cellEditor,&CellEditor::modified,this,[this,id]{
        auto *object=doc.find(id);
        if(!cellEditor || cellId!=id || !object) return;
        const auto before=doc;
        cellEditor->copySettings(*object);
        fitText(*object);
        cellEditor->display(*object);
        commit(before,"Edytuj komórkę");
    });
    connect(cellEditor,&CellEditor::execute,this,&CanvasManager::runCell);
    connect(cellEditor,&CellEditor::reset,this,[this,id]{resetCell(id);});
    connect(cellEditor,&CellEditor::restart,this,[this]{kernel.stop("Zrestartowano kernel"); emit status("Zrestartowano kernel Pythona");});
    connect(cellEditor,&CellEditor::stop,this,[this,id]{
        if(independent.activeId()==id) independent.stop();
        if(kernel.activeId()==id) kernel.stop();
    });
}

void CanvasManager::runCell() {
    const auto before=doc;
    auto *o=doc.find(cellId);
    if(!o || o->locked) return;
    auto &runner=o->shared ? kernel : independent;
    if(runner.busy() || independent.activeId()==cellId || kernel.activeId()==cellId) {
        emit status("Trwa wykonywanie komórki"); return;
    }
    o->runStatus="W toku"; o->elapsed=0; o->output.clear();
    cellEditor->display(*o);
    const auto running=*o;
    commit(before,"Uruchom komórkę");
    runner.run(running.id,running.language,running.label,running.shared,running.seconds);
}

void CanvasManager::resetCell(const QString &id) {
    const auto before=doc;
    auto *cell=doc.find(id);
    if(!cell || cell->kind!=Kind::Cell || cell->locked) return;
    independent.reset(id); kernel.reset(id);
    cell->output.clear(); cell->runStatus="Gotowa"; cell->elapsed=0;
    fitText(*cell);
    if(cellEditor && cellId==id) {cellEditor->display(*cell);cellEditor->focusSource();}
    commit(before,"Zresetuj komórkę");
}

QVector<Heading> CanvasManager::headings() const {
    QVector<Heading> rows;
    for(const auto &o:doc.objects) {
        const bool active=editor && edited==o.id;
        if(!active && (!hasHeadingStyles(o) || o.kind==Kind::Code || o.kind==Kind::Cell || o.kind==Kind::Formula ||
                       o.kind==Kind::Image || o.connector() || o.drawing() || o.kind==Kind::Card)) continue;
        const auto *visual=item(o.id);
        if(!visual) continue;
        auto stored=active?nullptr:textDocument(o);
        auto *text=active?editor->document():stored.get();
        if(!active) text->setTextWidth(o.size.width()*labelWidthFactor(o.kind));
        text->documentLayout()->documentSize();
        const auto inset=o.flowing()?QPointF():labelPosition(o,text->size().height());
        const auto activeIds=active?captureHeadingIds(*text):QMap<int,QString>{};
        for(auto block=text->begin();block.isValid();block=block.next()) {
            const int level=block.blockFormat().headingLevel();
            const auto content=block.text().trimmed();
            if(level<1 || level>3 || content.isEmpty()) continue;
            const int index=block.blockNumber();
            const auto rect=text->documentLayout()->blockBoundingRect(block);
            const auto scene=active?editor->mapRectToScene(rect):visual->mapRectToScene(rect.translated(inset));
            rows.append({active?activeIds.value(index):headingId(o,index),o.id,content,index,level,scene});
        }
    }
    return rows;
}

void CanvasManager::goToHeading(const QString &id) {
    finishEdit();
    const auto rows=headings();
    const auto h=std::find_if(rows.begin(),rows.end(),[&](const Heading &row){return row.id==id;});
    if(h==rows.end()) return;
    if(headingMotion) { headingMotion->stop(); headingMotion->deleteLater(); }
    const auto start=mapToScene(viewport()->rect().center());
    const auto size=mapToScene(viewport()->rect()).boundingRect().size();
    const auto target=h->sceneRect.topLeft()+QPointF(size.width()*.22,size.height()*.22);
    const auto reach=QRectF(target-QPointF(size.width()/2,size.height()/2),size);
    setSceneRect(sceneRect().united(reach.adjusted(-2,-2,2,2)));
    headingFlash=h->sceneRect; headingGlow=0;
    headingMotion=new QVariantAnimation(this);
    headingMotion->setDuration(1050);
    headingMotion->setStartValue(0.); headingMotion->setEndValue(1.);
    connect(headingMotion,&QVariantAnimation::valueChanged,this,[this,start,target](const QVariant &value){
        const qreal fraction=value.toReal();
        if(fraction<=.28) centerOn(start+(target-start)*QEasingCurve(QEasingCurve::InOutCubic).valueForProgress(fraction/.28));
        else {
            if(headingGlow==0 && fraction<.4) centerOn(target);
            headingGlow=1-(fraction-.28)/.72;
        }
        viewport()->update();
    });
    connect(headingMotion,&QVariantAnimation::finished,this,[this]{headingGlow=0;viewport()->update();});
    headingMotion->start();
}

void CanvasManager::modifyHeading(const QString &id,const QString &name,int level) {
    finishEdit();
    for(const auto &h:headings()) if(h.id==id) {
        const auto before=doc;
        auto *object=doc.find(h.object);
        if(!object || object->locked) return;
        auto text=textDocument(*object);
        restoreHeadingIds(*text,*object);
        QTextCursor cursor(text->findBlockByNumber(h.block));
        if(level>0) applyHeadingLevel(cursor,level);
        else if(!name.isEmpty() && name!=h.text) {
            cursor.movePosition(QTextCursor::StartOfBlock);
            cursor.movePosition(QTextCursor::EndOfBlock,QTextCursor::KeepAnchor);
            cursor.insertText(QString(name).replace(QRegularExpression("[\\r\\n]+")," "));
        } else return;
        object->html=text->toHtml();
        object->headingIds=captureHeadingIds(*text);
        fitText(*object);
        commit(before,level?"Zmień poziom nagłówka":"Zmień nazwę nagłówka");
        return;
    }
}

void CanvasManager::hideHeading(const QString &id) {
    finishEdit();
    if(doc.hiddenHeadings.contains(id)) return;
    const auto before=doc;
    doc.hiddenHeadings.append(id);
    commit(before,"Usuń ze spisu nagłówków");
}

void CanvasManager::moveHeading(const QString &id,const QString &target,bool after) {
    finishEdit();
    auto rows=orderHeadings(orderHeadings(headings(),doc.headingCreation),doc.outlineOrder);
    int from=-1,to=-1;
    for(int i=0;i<rows.size();++i) {
        if(rows[i].id==id) from=i;
        if(rows[i].id==target) to=i;
    }
    if(from<0 || to<0 || from==to || rows[from].level!=rows[to].level) return;
    auto endOfBranch=[&](int i){
        int end=i+1;
        while(end<rows.size() && rows[end].level>rows[i].level) ++end;
        return end;
    };
    const int end=endOfBranch(from);
    if(to>=from && to<end) return;
    int dest=after?endOfBranch(to):to;
    const auto branch=rows.mid(from,end-from);
    rows.remove(from,end-from);
    if(dest>=end) dest-=end-from;
    for(const auto &h:branch) rows.insert(dest++,h);
    QStringList order;
    for(const auto &h:rows) order.append(h.id);
    if(order==doc.outlineOrder) return;
    const auto before=doc;
    doc.outlineOrder=order;
    commit(before,"Zmień kolejność nagłówków");
}


bool CanvasManager::beginUmlHandle(const Object &edge,const CanvasObject &visual,QPointF point,qreal tolerance) {
    const auto near=[&](QPointF at){return QLineF(at,point).length()<tolerance;};
    const auto &waypoints=edge.uml.manual?edge.uml.waypoints:edge.routed;
    const int first=edge.uml.manual?0:1;
    const int count=waypoints.size()-(edge.uml.manual?0:1);
    for(int i=first;i<count;++i) if(near(waypoints[i])) {
        handle=8;umlHandleIndex=i-first;return true;
    }
    if(edge.route==1) for(int i=1;i<edge.routed.size();++i) {
        const auto a=edge.routed[i-1],b=edge.routed[i];
        if(QLineF(a,b).length()>=2*tolerance && near((a+b)/2)) {
            handle=9;umlHandleIndex=i;return true;
        }
    }
    const auto labels=static_cast<const UmlEdgeItem &>(visual).labels();
    for(int i=0;i<3;++i) if(labels[i].contains(visual.mapFromScene(point))) {
        handle=7;umlHandleIndex=i;return true;
    }
    return false;
}
