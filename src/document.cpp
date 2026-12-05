#include "uml.h"
#include "theme.h"
#include "document.h"
#include <QSaveFile>
#include <QImageReader>
#include <algorithm>
#include <cmath>

Object *DocumentManager::find(const QString &id) {
    const auto first=objects.begin();
    const auto last=objects.end();
    const auto it=std::find_if(first,last,[&](const Object &o){return o.id==id;});
    return it==last?nullptr:&*it;
}
const Object *DocumentManager::find(const QString &id) const {
    auto it = std::find_if(objects.begin(), objects.end(), [&](const Object &o){return o.id == id;});
    return it == objects.end() ? nullptr : &*it;
}
void DocumentManager::resolve() {
    QHash<QString,const Object *> nodes;
    for(const auto &o : std::as_const(objects)) if(!o.connector()) nodes.insert(o.id,&o);
    struct Endpoint { QPointF position,direction; };
    auto anchor=[&](const QString &id,QPointF fraction,QPointF fallback) -> Endpoint {
        const auto *node=nodes.value(id);
        if(!node) return {fallback,{}};
        QTransform rotation;
        rotation.rotate(node->angle);
        const auto position=node->pos+rotation.map(QPointF(node->size.width()*fraction.x(),node->size.height()*fraction.y()));
        return {position,rotation.map((fraction-QPointF(.5,.5))*2)};
    };
    struct Connection { qsizetype index; Endpoint from,to; };
    QVector<Connection> connections;
    const auto &stable=std::as_const(objects);
    for(qsizetype i=0;i<stable.size();++i) {
        const auto &o=stable[i];
        if(o.connector() && !umlEdge(o.kind)) connections.append({i,anchor(o.from,o.fromAnchor,o.pos),anchor(o.to,o.toAnchor,o.pos+o.end)});
    }
    for(const auto &connection : std::as_const(connections)) {
        auto &o=objects[connection.index];
        o.pos=connection.from.position;
        o.end=connection.to.position-o.pos;
        o.fromDirection=connection.from.direction;
        o.toDirection=connection.to.direction;
    }
    resolveUml(objects);
}
static QJsonArray point(QPointF p) { return {p.x(),p.y()}; }
static QPointF point(const QJsonValue &v) {
    const auto a=v.toArray();
    return a.size()==2 ? QPointF(a[0].toDouble(),a[1].toDouble()) : QPointF();
}
QByteArray StorageManager::encode(const DocumentManager &doc, bool assets) {
    QJsonArray items;
    QJsonObject resources;
    for (const auto &o : doc.objects) {
        QJsonArray points;
        for (auto p : o.points) points.append(point(p));
        QJsonObject row{{"id",o.id},{"kind",int(o.kind)},{"group",o.group},{"from",o.from},{"to",o.to},
            {"fa",point(o.fromAnchor)},{"ta",point(o.toAnchor)},{"html",o.html},{"label",o.label},
            {"language",o.language},{"pos",point(o.pos)},{"end",point(o.end)},{"size",QJsonArray{o.size.width(),o.size.height()}},
            {"ink",o.ink.name(QColor::HexArgb)},{"fill",o.fill.name(QColor::HexArgb)},{"stroke",o.stroke.name(QColor::HexArgb)},
            {"width",o.width},{"angle",o.angle},{"z",o.z},{"heads",o.heads},{"route",o.route},
            {"dash",o.dashed},{"locked",o.locked},{"points",points}};
        if (assets && !o.asset.isEmpty()) {
            const auto key=QString::fromLatin1(QCryptographicHash::hash(o.asset,QCryptographicHash::Sha256).toHex());
            if (!resources.contains(key)) resources[key]=QString::fromLatin1(o.asset.toBase64());
            row["asset"]=key;
        }
        if (o.kind == Kind::Cell)
            row["cell"] = QJsonObject{{"output",o.output},{"status",o.runStatus},{"shared",o.shared},
                {"collapsed",o.collapsed},{"numbers",o.numbers},{"seconds",o.seconds},{"elapsed",o.elapsed}};
        if(o.kind==Kind::Card) {
            const auto color=[](QColor c){return c.isValid()?c.name(QColor::HexArgb):QString();};
            row["card"]=QJsonObject{{"preset",o.card.preset},{"fill",color(o.card.fill)},{"border",color(o.card.border)},
                {"radius",o.card.radius},{"opacity",o.card.opacity},{"shadow",o.card.shadow},
                {"shadowEnabled",o.card.shadowEnabled},{"padding",o.card.padding},{"members",QJsonArray::fromStringList(o.card.members)}};
        }
        if(!o.headingIds.isEmpty()) {
            QJsonObject ids;
            for(auto it=o.headingIds.cbegin();it!=o.headingIds.cend();++it) ids[QString::number(it.key())]=it.value();
            row["headings"]=ids;
        }
        if(umlNode(o.kind) || umlEdge(o.kind)) row["uml"]=saveUml(o.uml);
        items.append(row);
    }
    QJsonObject root{{"version",1},{"title",doc.title},{"grid",doc.grid},{"snap",doc.snap},{"objects",items},{"assets",resources}};
    if(!doc.outlineOrder.isEmpty() || !doc.hiddenHeadings.isEmpty() || !doc.headingCreation.isEmpty())
        root["outline"]=QJsonObject{{"order",QJsonArray::fromStringList(doc.outlineOrder)},
            {"created",QJsonArray::fromStringList(doc.headingCreation)},{"hidden",QJsonArray::fromStringList(doc.hiddenHeadings)}};
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}
std::optional<DocumentManager> StorageManager::decode(const QByteArray &data) {
    QJsonParseError error;
    const auto root=QJsonDocument::fromJson(data,&error).object();
    if (error.error!=QJsonParseError::NoError || root["version"].toInt()!=1 || !root["objects"].isArray()) return {};
    DocumentManager doc;
    doc.title=root["title"].toString(doc.title);
    doc.grid=root["grid"].toBool(true);
    doc.snap=root["snap"].toBool();
    const auto outline=root["outline"].toObject();
    auto list=[&](const QString &key) {
        QStringList result;
        for(const auto &v:outline[key].toArray()) if(v.isString()) result.append(v.toString());
        result.removeDuplicates();
        return result;
    };
    doc.outlineOrder=list("order"); doc.headingCreation=list("created"); doc.hiddenHeadings=list("hidden");
    const auto resources=root["assets"].toObject();
    QHash<QString,Object> images;
    QSet<QString> ids;
    for (auto entry : root["objects"].toArray()) {
        const auto r=entry.toObject();
        Object o;
        o.id=r["id"].toString();
        const int kind=r["kind"].toInt(-1);
        if(o.id.isEmpty() || ids.contains(o.id) || kind<int(Kind::Text) || kind>int(Kind::UmlRealization)) return {};
        ids.insert(o.id);
        o.kind=Kind(kind); o.group=r["group"].toString(); o.from=r["from"].toString(); o.to=r["to"].toString();
        o.fromAnchor=point(r["fa"]); o.toAnchor=point(r["ta"]); o.pos=point(r["pos"]); o.end=point(r["end"]);
        auto size=point(r["size"]); o.size={qBound(16.,size.x(),100000.),qBound(16.,size.y(),100000.)};
        o.html=r["html"].toString(); o.label=r["label"].toString(); o.language=r["language"].toString("C++");
        const auto headings=r["headings"].toObject();
        for(auto it=headings.begin();it!=headings.end();++it) {
            bool ok;
            const int block=it.key().toInt(&ok);
            const auto id=it.value().toString();
            if(ok && block>=0 && !QUuid(id).isNull()) o.headingIds.insert(block,id);
        }
        if (o.kind == Kind::Cell) {
            const auto cell = r["cell"].toObject();
            o.output = cell["output"].toString();
            o.runStatus = cell["status"].toString("Gotowa");
            if (o.runStatus == "W toku") o.runStatus = "Przerwano";
            o.shared = cell["shared"].toBool() && o.language == "Python";
            o.numbers = cell["numbers"].toBool(true);
            o.collapsed = cell["collapsed"].toBool();
            o.seconds = qBound(1,cell["seconds"].toInt(10),120);
            o.elapsed = cell["elapsed"].toInteger();
        }
        if(o.kind==Kind::Card) {
            const auto c=r["card"].toObject();
            o.card.preset=qBound(0,c["preset"].toInt(),4);
            o.card.fill=QColor(c["fill"].toString()); o.card.border=QColor(c["border"].toString());
            o.card.radius=qBound(0.,c["radius"].toDouble(14),80.);
            o.card.opacity=qBound(0.,c["opacity"].toDouble(1),1.);
            o.card.shadow=qBound(0.,c["shadow"].toDouble(.45),1.);
            o.card.padding=qBound(0.,c["padding"].toDouble(20),100.);
            o.card.shadowEnabled=c["shadowEnabled"].toBool(true);
            for(const auto member:c["members"].toArray()) if(member.isString()) o.card.members.append(member.toString());
        }
        if(umlNode(o.kind) || umlEdge(o.kind)) loadUml(o.uml,r["uml"].toObject());
        o.ink=QColor(r["ink"].toString()); o.fill=QColor(r["fill"].toString()); o.stroke=QColor(r["stroke"].toString());
        o.width=qBound(.5,r["width"].toDouble(2),60.); o.angle=r["angle"].toDouble(); o.z=r["z"].toDouble();
        o.heads=qBound(0,r["heads"].toInt(1),2); o.route=qBound(0,r["route"].toInt(),2);
        o.dashed=r["dash"].toBool(); o.locked=r["locked"].toBool();
        for (auto p : r["points"].toArray()) o.points.append(point(p));
        if (o.kind==Kind::Image) {
            const auto key=r["asset"].toString();
            if (!images.contains(key)) {
                Object image;
                image.asset=QByteArray::fromBase64(resources[key].toString().toLatin1());
                if (!readImage(image)) return {};
                images.insert(key,image);
            }
            o.asset=images[key].asset;
            o.image=images[key].image;
        }
        doc.objects.append(o);
    }
    doc.resolve();
    return doc;
}
static bool atomicWrite(const QString &path, const QByteArray &data) {
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data)==data.size() && file.commit();
}
bool StorageManager::save(const QString &path,const QString &backup,const DocumentManager &doc) {
    const auto data=encode(doc);
    if (!atomicWrite(backup+".recovery",data)) return false;
    QFile prior(path);
    if (prior.exists()) {
        if (!prior.open(QIODevice::ReadOnly)) return false;
        const auto previous=prior.readAll();
        prior.close();
        const auto header=QJsonDocument::fromJson(previous).object();
        if (header["version"].toInt()==1 && !atomicWrite(backup,previous)) return false;
    }
    if (!atomicWrite(path,data)) return false;
    QFile::remove(backup+".recovery");
    return true;
}
bool StorageManager::readImage(Object &o) {
    if (o.asset.isEmpty() || o.asset.size()>64*1024*1024) return false;
    QBuffer buffer(&o.asset);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
#ifdef MARGINES_SVG
    const auto format = reader.format();
    if (format=="svg" || (format.isEmpty() && o.asset.contains("<svg"))) {
        const QSvgRenderer svg(o.asset);
        if (!svg.isValid()) return false;
        o.size=svg.defaultSize().isEmpty() ? QSizeF(320,240) : svg.defaultSize();
    } else
#endif
    {
        o.image=reader.read();
        if(o.image.isNull()) return false;
        o.size=o.image.size();
    }
    return true;
}
std::unique_ptr<QTextDocument> textDocument(const Object &o,bool dark) {
    auto doc=std::make_unique<QTextDocument>();
    doc->setDefaultFont(QFont(o.kind==Kind::Code ? "monospace" : "Sans Serif", o.kind==Kind::Formula ? 17 : 12));
    doc->setDocumentMargin(8);
    auto wrapping=doc->defaultTextOption();
    wrapping.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    doc->setDefaultTextOption(wrapping);
    if (o.kind == Kind::Cell) {
        const auto colors=ThemeManager::cell(dark);
        auto span=[](const QString &color,const QString &value) {
            return "<span style='color:"+color+"'>"+value.toHtmlEscaped()+"</span>";
        };
        QString html="<b>"+span(colors.ink,o.language)+"</b> · "
            +span(ThemeManager::failed(o.runStatus)?colors.error:colors.muted,o.runStatus+QString(" · %1 ms").arg(o.elapsed))
            +"<pre style='white-space:pre-wrap;color:"+colors.ink+"'>";
        const auto lines=o.label.split('\n');
        for(qsizetype i=0;i<lines.size();++i) {
            if(i) html+='\n';
            if(o.numbers) html+=span(colors.muted,QString("%1  ").arg(i+1));
            const auto &line=lines[i];
            auto matches=ThemeManager::tokens().globalMatch(line);
            qsizetype start=0;
            while(matches.hasNext()) {
                const auto match=matches.next();
                html+=line.mid(start,match.capturedStart()-start).toHtmlEscaped();
                html+=span(colors.token(match.captured()),match.captured());
                start=match.capturedEnd();
            }
            html+=line.mid(start).toHtmlEscaped();
        }
        html+="</pre>";
        if(!o.collapsed && !o.output.isEmpty())
            html+="<p><b>"+span(colors.muted,"Wynik")+"</b></p><pre style='white-space:pre-wrap;background-color:"
                +colors.output+"'>"+span(ThemeManager::failed(o.runStatus)?colors.error:colors.ink,o.output)+"</pre>";
        doc->setHtml(html);
    } else doc->setHtml(o.html);
    doc->setTextWidth(o.size.width());
    return doc;
}
QString codeHtml(const QString &source,const QString &language) {
    static const QRegularExpression tokens(R"rx(//[^\n]*|\#[^\n]*|"[^"\n]*"|'[^'\n]*'|\b\d+(?:\.\d+)?\b|\b(?:auto|bool|class|const|def|else|false|float|for|from|function|if|import|int|let|namespace|None|null|print|return|std|struct|true|var|void|while|yield)\b)rx");
    QString result="<p style='white-space:pre-wrap; font-family:monospace'>";
    qsizetype cursor=0;
    if (language!="Tekst") {
        auto matches=tokens.globalMatch(source);
        while(matches.hasNext()) {
            const auto m=matches.next();
            const auto token=m.captured();
            result+=source.mid(cursor,m.capturedStart()-cursor).toHtmlEscaped();
            const QString color=token.startsWith("//") || token.startsWith('#') ? "#64748b" :
                token.startsWith('"') || token.startsWith('\'') ? "#16806c" : "#7950ad";
            result+="<span style='color:"+color+"'>"+token.toHtmlEscaped()+"</span>";
            cursor=m.capturedEnd();
        }
    }
    return result+source.mid(cursor).toHtmlEscaped()+"</p>";
}
QString kindName(Kind k) {
    if(umlNode(k) || umlEdge(k)) return umlName(k).first;
    static const QStringList names={"Kursor","Tekst","Zdjęcie","Strzałka","Linia","Prostokąt",
        "Zaokrąglony prostokąt","Elipsa","Romb","Trójkąt","Ramka","Kod","Wzór","Tabela",
        "Ramka informacyjna","Rysowanie","Zakreślacz","Komórka kodu","Okienko"};
    return names.value(int(k));
}
