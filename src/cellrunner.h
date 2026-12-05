#pragma once
#include <QtCore>

class CellRunner : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    ~CellRunner() override;
    QString activeId() const { return current; }
    bool busy() const { return !current.isEmpty(); }
    void run(QString id, QString language, QString source, bool shared, int seconds);
    void reset(const QString &id);
    void stop(QString reason = "Zatrzymano");
signals:
    void progress(QString id, QString output, qint64 milliseconds);
    void result(QString id, QString output, QString status, qint64 milliseconds);
private:
    void launch();
    void drain();
    void finish(QString status);
    void discard();
    QProcess *process = nullptr;
    QTimer timer, preview;
    QElapsedTimer clock;
    QString current;
    QByteArray marker, buffer;
    bool persistent = false, cancelling = false;
};
