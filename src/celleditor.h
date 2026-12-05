#pragma once
#include "document.h"

class CellEditor final : public QWidget {
    Q_OBJECT
public:
    explicit CellEditor(const Object &object);
    void copySettings(Object &object) const;
    void display(const Object &object);
    void focusSource();
    void setDark(bool dark);
signals:
    void modified();
    void execute();
    void reset();
    void stop();
    void restart();
private:
    QPlainTextEdit *source, *output;
    QComboBox *language;
    QLabel *status;
    QAction *shared, *restartAction, *numbers, *collapse;
    QSyntaxHighlighter *syntax=nullptr;
    int seconds;
};
