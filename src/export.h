#pragma once
#include "canvas.h"
#include <QPageSize>

struct ExportOptions {
    bool a3=false, landscape=false, autoScale=true, numbers=true, continuous=false;
    qreal margin=15;
    QColor background=Qt::white;
    QSizeF sheet() const;
    qreal padding() const { return margin*72/25.4; }
};
struct PageSlice {
    QRectF source;
    QSizeF sheet;
    qreal scale=1;
};
struct ExportJob {
    DocumentManager document;
    ExportOptions options;
    QVector<PageSlice> pages;
    QVector<qreal> safeBreaks;
};
class PaginationEngine {
public:
    static ExportJob plan(DocumentManager document,ExportOptions settings,const QVector<qreal> &manual={});
};
class ExportManager {
public:
    static QVector<QImage> preview(const ExportJob &job);
    static bool write(const QString &path,const ExportJob &job);
    static void showDialog(QWidget *parent,DocumentManager doc,const QString &directory);
};
