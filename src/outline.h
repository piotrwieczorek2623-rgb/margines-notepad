#pragma once
#include "document.h"

struct Heading {
    QString id, object, text;
    int block=0, level=0;
    QRectF sceneRect;
};

QString headingId(const Object &object,int block);
void restoreHeadingIds(QTextDocument &text,const Object &object);
QMap<int,QString> captureHeadingIds(QTextDocument &text);
bool hasHeadingStyles(const Object &object);
void applyHeadingLevel(QTextCursor &cursor,int level);
QVector<Heading> orderHeadings(QVector<Heading> entries,const QStringList &order);

class OutlinePanel final : public QWidget {
    Q_OBJECT
public:
    explicit OutlinePanel(QWidget *parent=nullptr);
    void showNote(const QString &key);
    void display(QString title,QVector<Heading> entries,const DocumentManager &doc);
signals:
    void back();
    void jump(QString id);
    void rename(QString id,QString title);
    void changeLevel(QString id,int level);
    void hideHeading(QString id);
    void reorder(QString from,QString to,bool after);
    void refresh();
private:
    void rebuild();
    void menu(QPoint point);
    void storeView();
    QString key,last;
    QStringList collapsed;
    QVector<Heading> entries;
    QStringList manual,creation;
    QTreeWidget *tree;
    QLabel *caption,*count;
    QLineEdit *search;
    QComboBox *sort;
};
