#pragma once
#include <QtWidgets>
#ifdef MARGINES_SVG
#include <QtSvg/QSvgRenderer>
#endif
#include <optional>
#include <memory>

enum class Kind { Select, Text, Image, Arrow, Line, Rectangle, Rounded, Ellipse,
                  Diamond, Triangle, Frame, Code, Formula, Table, Callout, Pen, Marker, Cell, Card,
                  UmlClass, UmlAbstract, UmlInterface, UmlObject, UmlAttributes, UmlMethods,
                  UmlEnum, UmlPackage, UmlComment,
                  UmlInheritance, UmlComposition, UmlAggregation, UmlAssociation, UmlDirected,
                  UmlDependency, UmlRealization };
inline bool umlNode(Kind kind) {return kind>=Kind::UmlClass && kind<=Kind::UmlComment;}
inline bool umlEdge(Kind kind) {return kind>=Kind::UmlInheritance && kind<=Kind::UmlRealization;}
inline QString uid() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }

struct CardStyle {
    int preset = 0;
    QColor fill, border;
    qreal radius = 14, opacity = 1, shadow = .45, padding = 20;
    bool shadowEnabled = true;
    QStringList members;
    bool operator==(const CardStyle &) const = default;
};
struct UmlData {
    QString name, attributes, methods, stereotype, family;
    QColor border;
    QString startMultiplicity, endMultiplicity, startRole, endRole;
    int style=0, fontSize=12;
    bool showAttributes=true, showMethods=true, shadow=true, manual=false;
    bool autoFrom=false,autoTo=false;
    qreal radius=9, curvature=.32;
    QVector<QPointF> waypoints;
    QPointF labelOffset,startOffset,endOffset;
    bool operator==(const UmlData &) const = default;
};
struct Object {
    QString id = uid(), group, from, to, html, label, language = "C++";
    QString output, runStatus = "Gotowa";
    bool shared = false, collapsed = false, numbers = true;
    int seconds = 10;
    qint64 elapsed = 0;
    CardStyle card;
    UmlData uml;
    QVector<QPointF> routed;
    bool umlBezier=false;
    QMap<int,QString> headingIds;
    Kind kind = Kind::Text;
    QPointF pos, end, fromAnchor{.5,.5}, toAnchor{.5,.5}, fromDirection, toDirection;
    QSizeF size{260,120};
    QColor ink{"#26334a"}, fill{"#e8efff"}, stroke{"#526dd8"};
    qreal width = 2, angle = 0, z = 0;
    int heads = 1, route = 0;
    bool dashed = false, locked = false;
    QPolygonF points;
    QByteArray asset;
    QImage image;
    bool connector() const { return kind == Kind::Arrow || kind == Kind::Line || umlEdge(kind); }
    bool flowing() const { return kind == Kind::Cell || kind == Kind::Text || kind == Kind::Code || kind == Kind::Formula || kind == Kind::Table; }
    bool drawing() const { return kind == Kind::Pen || kind == Kind::Marker; }
    QRectF box() const { return {{0,0}, size}; }
};
struct DocumentManager {
    QString title = "Nowa notatka";
    QVector<Object> objects;
    QStringList outlineOrder, headingCreation, hiddenHeadings;
    bool grid = true, snap = false;
    Object *find(const QString &id);
    const Object *find(const QString &id) const;
    void resolve();
};
class StorageManager {
public:
    static QByteArray encode(const DocumentManager &doc, bool assets = true);
    static std::optional<DocumentManager> decode(const QByteArray &data);
    static bool save(const QString &path, const QString &backup, const DocumentManager &doc);
    static bool readImage(Object &object);
};
std::unique_ptr<QTextDocument> textDocument(const Object &object,bool dark=false);
QString codeHtml(const QString &source, const QString &language);
QString kindName(Kind kind);
