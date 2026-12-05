#pragma once
#include <QPainter>
#include <memory>

class MathLayout {
public:
    explicit MathLayout(const QString &source);
    ~MathLayout();
    QSizeF size() const;
    void draw(QPainter &painter,QPointF topLeft,QColor color) const;
private:
    struct Box;
    class Parser;
    std::unique_ptr<Box> box;
};
