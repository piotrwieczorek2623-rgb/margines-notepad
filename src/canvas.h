#pragma once
#include "document.h"
#include "outline.h"
#include "cellrunner.h"
#include "celleditor.h"
#include "mathlayout.h"

class CanvasObject : public QGraphicsItem {
public:
    explicit CanvasObject(Object object);
    QRectF boundingRect() const override;
    QPainterPath shape() const override;
    void paint(QPainter *,const QStyleOptionGraphicsItem *,QWidget *) override;
    void updateObject(const Object &object);
    virtual QPainterPath outline() const;
    virtual void render(QPainter &p) const = 0;
    Object data;
    bool editing = false;
    void setDarkPaper(bool dark);
    bool darkPaper = false;
protected:
    virtual void rebuild() {}
};
class TextObject final : public CanvasObject {
public:
    explicit TextObject(Object object);
    void render(QPainter &) const override;
    void renderSlice(QPainter &,const QRectF &slice) const;
protected:
    void rebuild() override;
private:
    void renderBackdrop(QPainter &) const;
    std::unique_ptr<QTextDocument> text;
};
class FormulaObject final : public CanvasObject {
public:
    explicit FormulaObject(Object object);
    void render(QPainter &) const override;
protected:
    void rebuild() override;
private:
    std::unique_ptr<MathLayout> math;
};
class ImageObject final : public CanvasObject {
public:
    explicit ImageObject(Object object);
    void render(QPainter &) const override;
    QRectF boundingRect() const override;
    QPainterPath shape() const override;
private:
#ifdef MARGINES_SVG
    std::unique_ptr<QSvgRenderer> svg;
#endif
};
class ShapeObject final : public CanvasObject {
public:
    explicit ShapeObject(Object object);
    QPainterPath outline() const override;
    void render(QPainter &) const override;
protected:
    void rebuild() override;
private:
    std::unique_ptr<QTextDocument> text;
};
class ArrowObject final : public CanvasObject {
public:
    using CanvasObject::CanvasObject;
    QPainterPath outline() const override;
    QRectF boundingRect() const override;
    QPainterPath shape() const override;
    void render(QPainter &) const override;
};
CanvasObject *makeItem(const Object &object);
void fitText(Object &object);

class SelectionManager {
public:
    static void align(DocumentManager &,const QSet<QString> &,int mode);
    static QVector<Object> clone(const QVector<Object> &,QPointF offset);
};
class ToolManager {
public:
    Kind active = Kind::Select;
    bool attach = true;
    std::optional<Object> draft;
};
class CanvasManager;
class HistoryManager : public QUndoStack {
public:
    using QUndoStack::QUndoStack;
    void record(CanvasManager *,DocumentManager before,QString label);
};
class CanvasManager final : public QGraphicsView {
    Q_OBJECT
public:
    explicit CanvasManager(QWidget *parent=nullptr);
    DocumentManager doc;
    HistoryManager history;
    ToolManager tools;
    QSet<QString> selected;
    void load(DocumentManager document);
    void apply(DocumentManager document);
    void commit(DocumentManager previous,const QString &label);
    void choose(Kind kind);
    void zoom(qreal factor);
    void resetZoom();
    void add(Object object,bool edit=false);
    void expand();
    void finishEdit();
    void checkpointEdit();
    void stopCells();
    bool editing() const { return editor || cellEditor; }
    void importFiles(const QList<QUrl> &urls,QPointF position);
    void paste(bool rich=false);
    void copy();
    void operate(int action);
    void properties();
    QVector<Heading> headings() const;
    void goToHeading(const QString &id);
    void modifyHeading(const QString &id,const QString &name,int level=0);
    void hideHeading(const QString &id);
    void moveHeading(const QString &id,const QString &target,bool after);
    void surroundSelection(int padding);
    void stepLayer(bool higher);
    void setDark(bool value);
    Q_SIGNAL void themeChanged(bool dark);
    CanvasObject *item(const QString &id) const { return visuals.value(id); }
    QPointF insertion() const;
signals:
    void changed();
    void editPending();
    void zoomChanged(int percent);
    void toolChanged(Kind kind);
    void status(const QString &message);
protected:
    void drawBackground(QPainter *,const QRectF &) override;
    void drawForeground(QPainter *,const QRectF &) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void keyReleaseEvent(QKeyEvent *) override;
    void focusOutEvent(QFocusEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void dragEnterEvent(QDragEnterEvent *) override;
    void dragMoveEvent(QDragMoveEvent *) override;
    void dropEvent(QDropEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;
private:
    void sync();
    QVariantAnimation *headingMotion=nullptr;
    QRectF headingFlash;
    qreal headingGlow=0;
    void edit(const QString &id);
    void previewUml(const Object &value);
    void editUml(Object value,int compartment=0);
    void changeUmlRoute(const QString &id,int action,QPointF point={});
    CanvasObject *umlTarget(QPointF p) const;
    void resolveUmlDraft();
    bool beginUmlHandle(const Object &edge,const CanvasObject &visual,QPointF point,qreal tolerance);
    int umlHandleIndex=-1;
    QString umlHover;
    void cardProperties(Object value);
    qreal cardLayer() const;
    void formatBar();
    void editCell(QString id);
    void runCell();
    void resetCell(const QString &id);
    CellRunner independent, kernel;
    CellEditor *cellEditor = nullptr;
    QGraphicsProxyWidget *cellProxy = nullptr;
    QString cellId;
    void updateDraft();
    void anchor(Object &o,bool start,QPointF position);
    CanvasObject *hit(QPointF p,bool nodesOnly=false) const;
    QPointF snap(QPointF p) const;
    QPointF angled(QPointF start,QPointF end,Qt::KeyboardModifiers mods) const;
    void setSelection(QSet<QString> ids);
    void draftAt(QPointF p,Qt::KeyboardModifiers mods);
    void addImage(QImage image,QPointF at);
    QGraphicsScene world;
    QHash<QString,CanvasObject *> visuals;
    CanvasObject *preview = nullptr;
    QGraphicsTextItem *editor = nullptr;
    QWidget *format = nullptr;
    QString edited, handleId;
    QPointF press, pan, lastMouse;
    QRectF marquee;
    std::optional<DocumentManager> gesture;
    int handle = 0;
    quint64 generation = 0;
    bool dark = false, space = false, panning = false, selecting = false;
    bool moved = false;
    QVector<QLineF> guides;
};
class ShortcutManager {
public:
    static QKeySequence command(int key,bool shift=false) {
        return QKeySequence(QKeyCombination(Qt::ControlModifier | (shift ? Qt::ShiftModifier : Qt::NoModifier),Qt::Key(key)));
    }
    static std::optional<Kind> tool(int key);
};
