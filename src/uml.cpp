#include "uml.h"
#include <algorithm>
#include <limits>
#include <queue>

namespace {
struct UmlColors { QColor surface, header, line, ink, shadow; };
UmlColors paletteFor(int style,bool dark) {
    static constexpr QRgb colors[2][5][5]={
        {{0xfffafbfe,0xffedf0f7,0xff697587,0xff242e41,0x243b4864},
         {0xfff2f7ff,0xffdeebff,0xff4874a9,0xff263c57,0x24355696},
         {0xfff0f9f4,0xffdeefe5,0xff498267,0xff23463a,0x24346b53},
         {0xfffffaf0,0xfff9edcf,0xff9b733b,0xff573f23,0x24856227},
         {0xfffaf4ff,0xffede2fb,0xff8163aa,0xff49355c,0x24684298}},
        {{0xff262d3a,0xff31394a,0xff9ca9be,0xffeef2fb,0x6a090d17},
         {0xff233147,0xff2b405b,0xff91b7eb,0xffe6f0ff,0x6a080f22},
         {0xff253b35,0xff2d473d,0xff8ac8ac,0xffe5f7ef,0x6a081911},
         {0xff3d3426,0xff4b3e2c,0xffdcb77a,0xfffff1d8,0x6a1a1306},
         {0xff352a46,0xff443559,0xffc7abea,0xfff6ecff,0x6a160b22}}
    };
    const auto &c=colors[dark][qBound(0,style,4)];
    return {QColor::fromRgba(c[0]),QColor::fromRgba(c[1]),QColor::fromRgba(c[2]),QColor::fromRgba(c[3]),QColor::fromRgba(c[4])};
}

struct Compartment {int index; QString content, stereotype;};
QVector<Compartment> compartments(const Object &o) {
    const auto &u=o.uml;
    if(o.kind==Kind::UmlAttributes) return {{1,u.attributes,{}}};
    if(o.kind==Kind::UmlMethods) return {{2,u.methods,{}}};
    if(o.kind==Kind::UmlComment) return {{0,u.name,{}}};
    QVector<Compartment> parts{{0,u.name,u.stereotype}};
    if(u.showAttributes && o.kind!=Kind::UmlPackage) parts.append({1,u.attributes,{}});
    if(u.showMethods && o.kind!=Kind::UmlEnum && o.kind!=Kind::UmlPackage && o.kind!=Kind::UmlObject)
        parts.append({2,u.methods,{}});
    return parts;
}
std::unique_ptr<QTextDocument> compartmentText(const Object &o,const Compartment &part) {
    auto text=std::make_unique<QTextDocument>();
    QFont font(o.uml.family.isEmpty()?"Sans Serif":o.uml.family,o.uml.fontSize);
    const bool title=part.index==0 && o.kind!=Kind::UmlComment;
    font.setBold(title);
    font.setItalic(title && o.kind==Kind::UmlAbstract);
    font.setUnderline(title && o.kind==Kind::UmlObject);
    text->setDefaultFont(font);
    text->setDocumentMargin(0);
    static const QRegularExpression body(R"(<body[^>]*>(.*)</body>)",QRegularExpression::DotMatchesEverythingOption);
    const auto rich=body.match(part.content);
    text->setHtml(rich.hasMatch()?rich.captured(1):part.content);
    if(!part.stereotype.isEmpty()) {
        QTextCursor start(text.get());
        QTextCharFormat style; style.setFontWeight(QFont::Normal);style.setFontUnderline(false);
        style.setFontPointSize(qMax(8,o.uml.fontSize-2));
        start.insertText("«"+part.stereotype+"»",style); start.insertBlock();
    }
    if(title) {
        QTextCursor cursor(text.get()); cursor.select(QTextCursor::Document);
        QTextBlockFormat center;center.setAlignment(Qt::AlignHCenter);
        cursor.mergeBlockFormat(center);
    }
    QTextOption wrap; wrap.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    text->setDefaultTextOption(wrap);
    text->setTextWidth(qMax(12.,o.size.width()-20));
    return text;
}

QPointF normalized(QPointF point) {
    const auto length=std::hypot(point.x(),point.y());
    return length>.001?point/length:QPointF(1,0);
}
bool clearSegment(QPointF a,QPointF b,const QVector<QRectF> &boxes) {
    // Clip a segment to each open rectangle. The outline of the clearance area is usable.
    for(const auto &obstacle:boxes) {
        const auto r=obstacle.adjusted(.01,.01,-.01,-.01);
        qreal enter=0,exit=1;
        const auto clip=[&](qreal start,qreal end,qreal low,qreal high) {
            const auto delta=end-start;
            if(qFuzzyIsNull(delta)) return start>low && start<high;
            auto p=(low-start)/delta, q=(high-start)/delta;
            if(p>q) std::swap(p,q);
            enter=qMax(p,enter);exit=qMin(q,exit);
            return enter<exit;
        };
        if(clip(a.x(),b.x(),r.left(),r.right()) && clip(a.y(),b.y(),r.top(),r.bottom())) return false;
    }
    return true;
}
QVector<QPointF> simplify(QVector<QPointF> points) {
    QVector<QPointF> clean;
    for(const auto &p:points) {
        if(!clean.isEmpty() && QLineF(p,clean.last()).length()<.01) continue;
        if(clean.size()>=2) {
            const auto a=clean.last()-clean[clean.size()-2], b=p-clean.last();
            if(qAbs(a.x()*b.y()-a.y()*b.x())<.01 && QPointF::dotProduct(a,b)>0) clean.removeLast();
        }
        clean.append(p);
    }
    return clean;
}
QVector<QPointF> orthogonal(QPointF a,QPointF b,const QVector<QRectF> &boxes) {
    QVector<QPointF> best;
    qreal bestCost=std::numeric_limits<qreal>::max();
    auto consider=[&](QVector<QPointF> path) {
        path=simplify(path);
        qreal cost=qMax(0,path.size()-2)*18;
        for(int i=1;i<path.size();++i) {
            if(!clearSegment(path[i-1],path[i],boxes)) return;
            cost+=QLineF(path[i-1],path[i]).length();
        }
        if(cost<bestCost) {bestCost=cost;best=path;}
    };
    consider({a,{b.x(),a.y()},b});
    consider({a,{a.x(),b.y()},b});
    if(!best.isEmpty()) return best;
    QVector<qreal> xs{a.x(),b.x()},ys{a.y(),b.y()};
    for(const auto &box:boxes) {
        xs<<box.left()<<box.right(); ys<<box.top()<<box.bottom();
        consider({a,{box.left(),a.y()},{box.left(),b.y()},b});
        consider({a,{box.right(),a.y()},{box.right(),b.y()},b});
        consider({a,{a.x(),box.top()},{b.x(),box.top()},b});
        consider({a,{a.x(),box.bottom()},{b.x(),box.bottom()},b});
    }
    if(!best.isEmpty()) return best;
    auto sortUnique=[](auto &v){std::sort(v.begin(),v.end());v.erase(std::unique(v.begin(),v.end()),v.end());};
    sortUnique(xs);sortUnique(ys);
    const int cols=xs.size(),rows=ys.size();
    if(qint64(cols)*rows>18000) return {};
    auto node=[&](QPointF p){return ys.indexOf(p.y())*cols+xs.indexOf(p.x());};
    auto coord=[&](int n){return QPointF(xs[n%cols],ys[n/cols]);};
    const int source=node(a),goal=node(b);
    using QueueEntry=std::pair<qreal,int>;
    std::priority_queue<QueueEntry,std::vector<QueueEntry>,std::greater<QueueEntry>> queue;
    QVector<qreal> distance(cols*rows*2,std::numeric_limits<qreal>::infinity());
    QVector<int> parent(distance.size(),-1);
    for(const int d:{0,1}) {distance[source*2+d]=0;queue.push({0,source*2+d});}
    int end=-1;
    while(!queue.empty()) {
        const auto [cost,state]=queue.top(); queue.pop();
        if(cost>distance[state]) continue;
        const int n=state/2;
        if(n==goal) {end=state;break;}
        const auto p=coord(n);
        for(const auto &[next,axis]:std::initializer_list<std::pair<int,int>>{
            {n%cols>0?n-1:-1,0},{n%cols+1<cols?n+1:-1,0},
            {n>=cols?n-cols:-1,1},{n+cols<cols*rows?n+cols:-1,1}}) {
            if(next<0) continue;
            const auto q=coord(next);
            const auto candidate=cost+QLineF(p,q).length()+(state%2!=axis?18:0);
            const auto index=next*2+axis;
            if(candidate>=distance[index] || !clearSegment(p,q,boxes)) continue;
            distance[index]=candidate;parent[index]=state;queue.push({candidate,index});
        }
    }
    QVector<QPointF> result;
    for(int n=end;n>=0;n=parent[n]) result.prepend(coord(n/2));
    return simplify(result);
}
QVector<QPointF> axisPath(const QVector<QPointF> &points) {
    QVector<QPointF> route;
    if(points.isEmpty()) return route;
    route.append(points.first());
    for(int i=1;i<points.size();++i) {
        const auto a=points[i-1],b=points[i];
        if(a.x()!=b.x() && a.y()!=b.y()) route.append({b.x(),a.y()});
        route.append(b);
    }
    return simplify(route);
}

QRectF labelBox(QPointF center,const QString &label) {
    if(label.isEmpty()) return {};
    const auto font=QFont("Sans Serif",9);
    const auto metrics=QFontMetricsF(font);
    qreal width=0;
    for(const auto &line:label.split('\n')) width=qMax(width,metrics.horizontalAdvance(line));
    const auto height=metrics.height()*(label.count('\n')+1)+4;
    return {center.x()-width/2-5,center.y()-height/2,width+10,height};
}
QString endpointText(const QString &multiplicity,const QString &role) {
    return multiplicity.isEmpty()?role:role.isEmpty()?multiplicity:multiplicity+"\n"+role;
}
}

QPair<QString,QString> umlName(Kind kind) {
    static const std::pair<const char*,const char*> titles[]={
        {"Klasa","Class"},{"Klasa abstrakcyjna","Abstract Class"},{"Interfejs","Interface"},{"Obiekt","Object"},
        {"Okienko atrybutów","Attributes"},{"Okienko metod","Methods"},{"Enumeracja","Enumeration"},{"Pakiet","Package"},
        {"Komentarz UML","UML Comment"},{"Dziedziczenie","Inheritance"},{"Kompozycja","Composition"},
        {"Agregacja","Aggregation"},{"Asocjacja","Association"},{"Asocjacja kierunkowa","Directed Association"},
        {"Zależność","Dependency"},{"Realizacja interfejsu","Realization"}
    };
    const auto at=int(kind)-int(Kind::UmlClass);
    if(at<0 || at>=int(std::size(titles))) return {};
    return {QString::fromUtf8(titles[at].first),QString::fromUtf8(titles[at].second)};
}

void setupUml(Object &o) {
    o.width=1.5;
    if(umlEdge(o.kind)) {o.route=1;return;}
    o.size.setWidth(222);
    o.uml.name=umlName(o.kind).first.toHtmlEscaped();
    if(o.kind==Kind::UmlClass) o.uml.name="Nowa klasa";
    if(o.kind==Kind::UmlAbstract) o.uml.name="Klasa bazowa";
    if(o.kind==Kind::UmlInterface) o.uml.stereotype="interface";
    if(o.kind==Kind::UmlEnum) o.uml.stereotype="enumeration";
    fitUml(o);
}
void fitUml(Object &o) {
    o.size.setWidth(qMax(115.,o.size.width()));
    qreal height=o.kind==Kind::UmlPackage?13:0;
    for(const auto &part:compartments(o)) {
        const auto text=compartmentText(o,part);
        height+=qMax(31.,text->size().height()+12);
    }
    o.size.setHeight(height);
}

UmlNodeItem::UmlNodeItem(Object o):CanvasObject(std::move(o)) {rebuild();}
void UmlNodeItem::rebuild() {
    parts.clear();
    qreal y=data.kind==Kind::UmlPackage?13:0;
    for(const auto &part:compartments(data)) {
        auto text=compartmentText(data,part);
        const auto height=qMax(31.,text->size().height()+12);
        parts.push_back({part.index,{0,y,data.size.width(),height},std::move(text)});
        y+=height;
    }
}
int UmlNodeItem::compartment(QPointF local) const {
    for(const auto &part:parts) if(part.box.contains(local)) return part.index;
    return parts.empty()?0:parts.front().index;
}
QRectF UmlNodeItem::boundingRect() const {
    const auto pad=qMax(8.,data.width/2+2.);
    return outline().boundingRect().adjusted(-pad,-pad,pad,pad);
}
QPainterPath UmlNodeItem::outline() const {
    QPainterPath path;
    const auto box=data.box();
    if(data.kind==Kind::UmlComment) {
        path.addPolygon(QPolygonF{{0,0},{box.right()-15,0},{box.right(),15},box.bottomRight(),box.bottomLeft()});
        path.closeSubpath();
    } else if(data.kind==Kind::UmlPackage) {
        path.addPolygon(QPolygonF{{0,0},{box.width()*.4,0},{box.width()*.48,13},{box.right(),13},box.bottomRight(),box.bottomLeft()});
        path.closeSubpath();
    } else path.addRoundedRect(box,5,5);
    return path;
}
void UmlNodeItem::render(QPainter &p) const {
    const auto c=paletteFor(data.uml.style,darkPaper);
    const auto path=outline();
    p.save();
    if(data.uml.shadow) {
        p.translate(0,3);p.setPen(Qt::NoPen);p.setBrush(c.shadow);p.drawPath(path);p.translate(0,-3);
    }
    p.fillPath(path,c.surface);
    p.save();p.setClipPath(path);
    for(const auto &part:parts) {
        if(part.index==0 && data.kind!=Kind::UmlComment) p.fillRect(part.box,c.header);
        if(part.box.y()>0) {
            p.setPen(QPen(c.line,.7));p.drawLine(part.box.topLeft(),part.box.topRight());
        }
        p.save();p.translate(part.box.topLeft()+QPointF(10,6));
        QAbstractTextDocumentLayout::PaintContext context;
        context.palette.setColor(QPalette::Text,c.ink);
        part.text->documentLayout()->draw(&p,context);
        p.restore();
    }
    p.restore();p.setPen(QPen(data.uml.border.isValid()?data.uml.border:c.line,data.width));p.setBrush(Qt::NoBrush);p.drawPath(path);
    if(data.kind==Kind::UmlComment) {
        const auto x=data.size.width();
        p.drawPolyline(QPolygonF{{x-15,0},{x-15,15},{x,15}});
    }
    p.restore();
}

QPointF umlAnchorNormal(QPointF f) {
    if(qFuzzyIsNull(f.x())) return {-1,0};
    if(qFuzzyCompare(f.x(),1.)) return {1,0};
    if(qFuzzyIsNull(f.y())) return {0,-1};
    return {0,1};
}
QPointF umlAnchorPoint(const Object &o,QPointF fraction) {
    auto x=fraction.x()*o.size.width(),y=fraction.y()*o.size.height();
    if(o.kind==Kind::UmlPackage && fraction.y()==0 && fraction.x()>.4)
        y=qBound(0.,(fraction.x()-.4)/.08*13,13.);
    if(o.kind==Kind::UmlPackage && fraction.x()==1) y=qMax(13.,y);
    if(o.kind==Kind::UmlComment && fraction.y()==0)
        y=qMax(0.,x-o.size.width()+15);
    if(o.kind==Kind::UmlComment && fraction.x()==1) y=qMax(15.,y);
    return {x,y};
}
QPointF umlAnchorAt(const Object &o,QPointF p) {
    const auto w=o.size.width(),h=o.size.height();
    const auto x=qBound(0.,p.x(),w), y=qBound(0.,p.y(),h);
    // Keep near-corner positions on the straight edge rather than the rounded arc.
    const auto fx=qBound(6/w,x/w,1-6/w),fy=qBound(6/h,y/h,1-6/h);
    const QPointF options[]={{0,fy},{1,fy},{fx,0},{fx,1}};
    const auto *best=std::min_element(std::begin(options),std::end(options),[&](QPointF a,QPointF b) {
        return QLineF(p,umlAnchorPoint(o,a)).length()<QLineF(p,umlAnchorPoint(o,b)).length();
    });
    return *best;
}

void resolveUml(QVector<Object> &objects) {
    const auto &read=std::as_const(objects);
    QHash<QString,int> nodes;
    QVector<QRectF> boxes, bodies;
    QHash<QString,int> parallel;
    for(int i=0;i<read.size();++i) if(umlNode(read[i].kind)) {
        nodes.insert(read[i].id,i);
        QTransform rotation;rotation.rotate(read[i].angle);
        const auto body=rotation.mapRect(read[i].box()).translated(read[i].pos);
        bodies.append(body);
        boxes.append(body.adjusted(-12,-12,12,12));
    }
    for(int i=0;i<read.size();++i) {
        if(!umlEdge(read[i].kind)) continue;
        auto &edge=objects[i];
        const auto from=nodes.value(edge.from,-1),to=nodes.value(edge.to,-1);
        auto a=edge.pos,b=edge.pos+edge.end;
        const auto center=[&](int index,QPointF fallback){
            return index<0?fallback:read[index].pos+read[index].box().center();
        };
        const auto ac=center(from,a),bc=center(to,b);
        const auto key=edge.from<edge.to?edge.from+"|"+edge.to:edge.to+"|"+edge.from;
        const auto lane=(edge.from.isEmpty()||edge.to.isEmpty())?0:parallel[key]++;
        auto resolveAnchor=[&](int index,QPointF other,QPointF &p,QPointF &normal,QPointF &fraction,bool automatic) {
            if(index<0) {normal={};return;}
            const auto &node=read[index];
            QTransform rotation;rotation.rotate(node.angle);
            if(automatic) {
                const auto local=rotation.inverted().map(other-node.pos);
                const auto delta=local-node.box().center();
                const auto shift=qBound(-.32,((lane+1)/2)*(lane%2?1:-1)*.12,.32);
                if(qAbs(delta.x())/node.size.width()>qAbs(delta.y())/node.size.height())
                    fraction={delta.x()<0?0.:1.,.5+shift};
                else fraction={.5+shift,delta.y()<0?0.:1.};
            }
            p=node.pos+rotation.map(umlAnchorPoint(node,fraction));
            normal=rotation.map(umlAnchorNormal(fraction));
        };
        resolveAnchor(from,bc,a,edge.fromDirection,edge.fromAnchor,edge.uml.autoFrom);
        resolveAnchor(to,ac,b,edge.toDirection,edge.toAnchor,edge.uml.autoTo);
        edge.pos=a;edge.end=b-a;
        edge.umlBezier=false;
        if(edge.uml.manual) {
            QVector<QPointF> path{a};path+=edge.uml.waypoints;path.append(b);
            edge.routed=edge.route==1?axisPath(path):simplify(path);
            continue;
        }
        if(edge.route==0 && clearSegment(a,b,bodies)) {edge.routed={a,b};continue;}
        const auto start=a+edge.fromDirection*21,finish=b+edge.toDirection*21;
        if(edge.route==2) {
            bool direct=true;
            const auto distance=qBound(20.,QLineF(start,finish).length()*edge.uml.curvature,150.);
            QPainterPath trial(start);
            trial.cubicTo(start+edge.fromDirection*distance,finish+edge.toDirection*distance,finish);
            QPointF previous=start;
            for(int sample=1;sample<=32 && direct;++sample) {
                const auto p=trial.pointAtPercent(sample/32.);
                direct=clearSegment(previous,p,boxes);previous=p;
            }
            if(direct) {edge.umlBezier=true;edge.routed={a,start,finish,b};continue;}
        }
        auto path=orthogonal(start,finish,boxes);
        if(path.isEmpty() && (edge.uml.autoFrom || edge.uml.autoTo)) {
            const auto sourceFraction=edge.fromAnchor,destFraction=edge.toAnchor;
            const auto sourceNormal=edge.fromDirection,destNormal=edge.toDirection;
            const QVector<QPointF> sides{{0,.5},{1,.5},{.5,0},{.5,1}};
            const auto fromOptions=edge.uml.autoFrom && from>=0?sides:QVector<QPointF>{sourceFraction};
            const auto toOptions=edge.uml.autoTo && to>=0?sides:QVector<QPointF>{destFraction};
            qreal cost=std::numeric_limits<qreal>::max();
            QPointF nextStart=a,nextEnd=b,nextFrom=sourceNormal,nextTo=destNormal;
            QPointF fromFraction=sourceFraction,toFraction=destFraction;
            for(const auto &source:fromOptions) for(const auto &dest:toOptions) {
                if(source==sourceFraction && dest==destFraction) continue;
                auto p=a,q=b,normalP=sourceNormal,normalQ=destNormal;
                auto s=source,t=dest;
                resolveAnchor(from,bc,p,normalP,s,false);
                resolveAnchor(to,ac,q,normalQ,t,false);
                const auto pLead=p+normalP*21,qLead=q+normalQ*21;
                if(!clearSegment(p,pLead,bodies) || !clearSegment(q,qLead,bodies)) continue;
                auto candidate=orthogonal(pLead,qLead,boxes);
                if(candidate.isEmpty()) continue;
                qreal length=(candidate.size()-2)*18;
                for(int n=1;n<candidate.size();++n) length+=QLineF(candidate[n-1],candidate[n]).length();
                if(length>=cost) continue;
                cost=length;path=std::move(candidate);nextStart=p;nextEnd=q;nextFrom=normalP;nextTo=normalQ;
                fromFraction=s;toFraction=t;
            }
            if(!path.isEmpty()) {
                a=nextStart;b=nextEnd;edge.pos=a;edge.end=b-a;
                edge.fromDirection=nextFrom;edge.toDirection=nextTo;
                edge.fromAnchor=fromFraction;edge.toAnchor=toFraction;
            }
        }
        if(path.isEmpty()) {
            // An overlapping diagram can cover an endpoint completely.
            path=axisPath({start,finish});
        }
        path.prepend(a);path.append(b);
        edge.routed=simplify(path);
    }
}

QPainterPath UmlEdgeItem::outline() const {
    const auto &route=data.routed;
    QPainterPath path(QPointF(0,0));
    if(route.size()<2) {path.lineTo(data.end);return path;}
    if(data.umlBezier && route.size()==4) {
        const auto a=route[1]-data.pos,b=route[2]-data.pos;
        const auto reach=qBound(20.,QLineF(a,b).length()*data.uml.curvature,150.);
        path.lineTo(a);
        path.cubicTo(a+data.fromDirection*reach,b+data.toDirection*reach,b);
        path.lineTo(data.end);
        return path;
    }
    for(int i=1;i<route.size()-1;++i) {
        const auto point=route[i]-data.pos;
        const auto in=route[i-1]-route[i],out=route[i+1]-route[i];
        const auto radius=data.route==2
            ?qMin(data.uml.manual?40.:10.,data.uml.curvature*qMin(QLineF({},in).length(),QLineF({},out).length()))
            :qMin(data.uml.manual?data.uml.radius:qMin(10.,data.uml.radius),qMin(QLineF({},in).length(),QLineF({},out).length())/2);
        if(radius<=0 || data.route==0) path.lineTo(point);
        else {
            path.lineTo(point+normalized(in)*radius);
            path.quadTo(point,point+normalized(out)*radius);
        }
    }
    path.lineTo(route.last()-data.pos);
    return path;
}
std::array<QRectF,3> UmlEdgeItem::labels() const {
    const auto path=outline();
    const auto &u=data.uml;
    const auto normal=[](QPointF v){return normalized({v.y(),-v.x()});};
    const auto start=path.pointAtPercent(.025),end=path.pointAtPercent(.975);
    const auto nearStart=normalized(path.pointAtPercent(.075)-start);
    const auto nearEnd=normalized(end-path.pointAtPercent(.925));
    return {labelBox(path.pointAtPercent(.5)+QPointF(0,-17)+u.labelOffset,data.label),
        labelBox(start+nearStart*18+normal(nearStart)*15+u.startOffset,endpointText(u.startMultiplicity,u.startRole)),
        labelBox(end-nearEnd*18+normal(nearEnd)*15+u.endOffset,endpointText(u.endMultiplicity,u.endRole))};
}
QRectF UmlEdgeItem::boundingRect() const {
    const auto pad=qMax(24.,data.width*3);
    auto bounds=outline().boundingRect().adjusted(-pad,-pad,pad,pad);
    for(const auto &label:labels()) if(!label.isEmpty()) bounds=bounds.united(label);
    return bounds;
}
QPainterPath UmlEdgeItem::shape() const {
    QPainterPathStroker stroke;
    stroke.setWidth(qMax(13.,data.width+4));
    auto hit=stroke.createStroke(outline());
    for(const auto &label:labels()) if(!label.isEmpty()) hit.addRect(label);
    return hit;
}
void UmlEdgeItem::render(QPainter &p) const {
    const auto c=paletteFor(data.uml.style,darkPaper);
    const bool dashed=data.kind==Kind::UmlDependency || data.kind==Kind::UmlRealization;
    const bool diamond=data.kind==Kind::UmlComposition || data.kind==Kind::UmlAggregation;
    const bool triangle=data.kind==Kind::UmlInheritance || data.kind==Kind::UmlRealization;
    const bool open=data.kind==Kind::UmlDirected || data.kind==Kind::UmlDependency;
    const auto path=outline();
    const auto tip=diamond?QPointF():data.end;
    QPointF inner;
    const auto &route=data.routed;
    if(route.size()>=2) inner=(diamond?route[1]:route[route.size()-2])-data.pos;
    else inner=diamond?data.end:QPointF();
    const auto axis=normalized(inner-tip);
    const QPointF side{-axis.y(),axis.x()};
    const auto lineColor=data.uml.border.isValid()?data.uml.border:c.line;
    p.save();p.setBrush(Qt::NoBrush);
    p.setPen(QPen(lineColor,data.width,dashed?Qt::DashLine:Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    if(triangle || diamond) {
        QPainterPath symbol;
        QPolygonF polygon{tip,tip+axis*11+side*6};
        if(diamond) polygon<<tip+axis*22;
        polygon<<tip+axis*11-side*6;
        symbol.addPolygon(polygon);symbol.closeSubpath();
        p.save();
        QPainterPath clip;clip.addRect(boundingRect());
        p.setClipPath(clip.subtracted(symbol),Qt::IntersectClip);
        p.drawPath(path);p.restore();
        p.setPen(QPen(lineColor,data.width,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.setBrush(data.kind==Kind::UmlComposition?lineColor:c.surface);
        p.drawPath(symbol);
    } else {
        p.drawPath(path);
        if(open) {
            p.setPen(QPen(lineColor,data.width,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            p.drawPolyline(QPolygonF{tip+axis*11+side*6,tip,tip+axis*11-side*6});
        }
    }
    p.setFont(QFont("Sans Serif",9));
    const auto boxes=labels();
    const auto &u=data.uml;
    const QString text[]={data.label,endpointText(u.startMultiplicity,u.startRole),endpointText(u.endMultiplicity,u.endRole)};
    for(int i=0;i<3;++i) if(!boxes[i].isEmpty()) {
        p.setPen(Qt::NoPen);p.setBrush(c.surface);p.drawRoundedRect(boxes[i],4,4);
        p.setPen(c.ink);p.drawText(boxes[i],Qt::AlignCenter,text[i]);
    }
    p.restore();
}

QIcon umlIcon(Kind kind,bool dark) {
    QPixmap pixmap(72,48);
    pixmap.setDevicePixelRatio(2);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);p.setRenderHint(QPainter::Antialiasing);
    p.translate(3,3);
    Object o;o.kind=kind;setupUml(o);
    if(umlEdge(kind)) {
        o.end={30,0};o.width=1.2;
        UmlEdgeItem item(o);item.setDarkPaper(dark);
        p.translate(0,9);item.render(p);
    } else {
        const auto c=paletteFor(0,dark);
        p.setPen(QPen(c.line,1.2));p.setBrush(c.surface);
        if(kind==Kind::UmlComment) p.drawPolygon(QPolygonF{{4,1},{22,1},{27,6},{27,17},{4,17}});
        else if(kind==Kind::UmlPackage) p.drawPolygon(QPolygonF{{4,0},{14,0},{17,4},{27,4},{27,17},{4,17}});
        else {
            p.drawRoundedRect(QRectF(4,1,23,16),2,2);
            if(kind!=Kind::UmlAttributes && kind!=Kind::UmlMethods) p.drawLine(4,7,27,7);
            if(kind==Kind::UmlClass || kind==Kind::UmlAbstract || kind==Kind::UmlInterface) p.drawLine(4,12,27,12);
            p.setFont(QFont("Sans Serif",6,QFont::DemiBold,kind==Kind::UmlAbstract));
            const QString text=kind==Kind::UmlInterface?"«I»":kind==Kind::UmlEnum?"E":kind==Kind::UmlMethods?"+ f()":kind==Kind::UmlAttributes?"− a":"";
            p.drawText(QRectF(4,kind==Kind::UmlInterface || kind==Kind::UmlEnum?-1:3,23,16),Qt::AlignCenter,text);
        }
    }
    return QIcon(pixmap);
}

QJsonObject saveUml(const UmlData &u) {
    const auto pos=[](QPointF p){return QJsonArray{p.x(),p.y()};};
    QJsonArray points;
    for(const auto &p:u.waypoints) points.append(pos(p));
    return {{"name",u.name},{"attributes",u.attributes},{"methods",u.methods},{"stereotype",u.stereotype},{"family",u.family},
            {"fontSize",u.fontSize},{"style",u.style},{"showAttributes",u.showAttributes},{"showMethods",u.showMethods},
            {"shadow",u.shadow},{"manual",u.manual},{"autoFrom",u.autoFrom},{"autoTo",u.autoTo},{"points",points},
            {"radius",u.radius},{"curvature",u.curvature},{"startMultiplicity",u.startMultiplicity},{"endMultiplicity",u.endMultiplicity},
            {"startRole",u.startRole},{"endRole",u.endRole},{"labelOffset",pos(u.labelOffset)},{"startOffset",pos(u.startOffset)},
            {"endOffset",pos(u.endOffset)},{"border",u.border.isValid()?u.border.name(QColor::HexArgb):QString()}};
}
void loadUml(UmlData &u,const QJsonObject &r) {
    const auto pos=[](const QJsonValue &v){const auto a=v.toArray();return a.size()==2?QPointF(a[0].toDouble(),a[1].toDouble()):QPointF();};
    u.name=r["name"].toString();u.attributes=r["attributes"].toString();u.methods=r["methods"].toString();
    u.stereotype=r["stereotype"].toString();u.family=r["family"].toString();
    u.fontSize=qBound(8,r["fontSize"].toInt(12),36);u.style=qBound(0,r["style"].toInt(),4);
    u.showAttributes=r["showAttributes"].toBool(true);u.showMethods=r["showMethods"].toBool(true);
    u.shadow=r["shadow"].toBool(true);u.manual=r["manual"].toBool();
    u.autoFrom=r["autoFrom"].toBool();u.autoTo=r["autoTo"].toBool();
    for(const auto &point:r["points"].toArray()) u.waypoints.append(pos(point));
    u.radius=qBound(0.,r["radius"].toDouble(9),40.);u.curvature=qBound(.05,r["curvature"].toDouble(.32),1.);
    u.startMultiplicity=r["startMultiplicity"].toString();u.endMultiplicity=r["endMultiplicity"].toString();
    u.startRole=r["startRole"].toString();u.endRole=r["endRole"].toString();
    u.labelOffset=pos(r["labelOffset"]);u.startOffset=pos(r["startOffset"]);u.endOffset=pos(r["endOffset"]);
    u.border=QColor(r["border"].toString());
}
