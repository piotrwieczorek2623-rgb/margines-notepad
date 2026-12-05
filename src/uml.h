#pragma once
#include "canvas.h"

class UmlNodeItem final : public CanvasObject {
public:
    explicit UmlNodeItem(Object object);
    QPainterPath outline() const override;
    QRectF boundingRect() const override;
    void render(QPainter &p) const override;
    int compartment(QPointF local) const;
protected:
    void rebuild() override;
private:
    struct Part { int index; QRectF box; std::unique_ptr<QTextDocument> text; };
    std::vector<Part> parts;
};

class UmlEdgeItem final : public CanvasObject {
public:
    using CanvasObject::CanvasObject;
    QPainterPath outline() const override;
    QRectF boundingRect() const override;
    QPainterPath shape() const override;
    void render(QPainter &p) const override;
    std::array<QRectF,3> labels() const;
};

void setupUml(Object &object);
void fitUml(Object &object);
void resolveUml(QVector<Object> &objects);
QPointF umlAnchorPoint(const Object &object,QPointF fraction);
QPointF umlAnchorAt(const Object &object,QPointF local);
QPointF umlAnchorNormal(QPointF fraction);
QPair<QString,QString> umlName(Kind kind);
QIcon umlIcon(Kind kind,bool dark);
QJsonObject saveUml(const UmlData &data);
void loadUml(UmlData &data,const QJsonObject &json);
