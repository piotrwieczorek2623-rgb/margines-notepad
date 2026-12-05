#pragma once
#include <QtWidgets>

struct CellColors {
    QString surface, base, output, ink, muted, border, selected, selectionInk;
    QString keyword, string, comment, number, error, hover;
    QString token(const QString &text) const;
};
class ThemeManager {
public:
    static CellColors cell(bool dark);
    static void apply(QWidget &window,bool dark);
    static void transition(QWidget &window);
    static void animateMenu(QMenu *menu);
    static const QRegularExpression &tokens();
    static bool failed(const QString &status);
};
