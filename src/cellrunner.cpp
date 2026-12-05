#include "cellrunner.h"

CellRunner::~CellRunner() { discard(); }

void CellRunner::discard() {
    if (!process) return;
    auto *old = std::exchange(process, nullptr);
    old->disconnect(this);
    if (old->state() == QProcess::NotRunning) { old->deleteLater(); return; }
    // Reap the namespace supervisor even when its editor closes immediately.
    old->setParent(QCoreApplication::instance());
    connect(old,&QProcess::finished,old,&QObject::deleteLater);
    old->kill();
}

void CellRunner::reset(const QString &id) {
    if(current!=id || cancelling) return;
    if(!persistent || !process) {
        current.clear(); buffer.clear();
        stop();
        return;
    }
    cancelling=true;
    preview.stop(); timer.stop(); buffer.clear();
    const QJsonObject command{{"cancel",QString::fromLatin1(marker)}};
    process->write(QJsonDocument(command).toJson(QJsonDocument::Compact)+'\n');
}

void CellRunner::stop(QString reason) {
    discard();
    finish(reason);
}

void CellRunner::finish(QString status) {
    timer.stop();
    preview.stop();
    if (current.isEmpty()) return;
    const auto id = std::exchange(current, {});
    const auto output=std::exchange(buffer,{});
    if(!std::exchange(cancelling,false))
        emit result(id,QString::fromUtf8(output),status,clock.elapsed());
}

void CellRunner::drain() {
    if (!process) return;
    buffer += process->readAll();
    if (buffer.size() > 128 * 1024) {
        buffer.truncate(128 * 1024);
        if(!cancelling) {stop("Przekroczono limit wyniku");return;}
        buffer=buffer.right(256);
    }
    const auto pos = buffer.lastIndexOf(marker);
    if (pos < 0 || !buffer.endsWith('\n')) {
        if (!current.isEmpty() && !cancelling && !preview.isActive()) preview.start(100);
        return;
    }
    bool valid = false;
    const int code = buffer.mid(pos + marker.size()).trimmed().toInt(&valid);
    if (!valid) return;
    buffer.truncate(pos);
    if (!persistent) discard();
    finish(QString("Kod zakończenia %1").arg(code));
}

void CellRunner::launch() {
    static const bool registered = []{ Q_INIT_RESOURCE(cell); return true; }();
    Q_UNUSED(registered);
    QFile worker(":/cells/cellworker.py");
    if (!worker.open(QIODevice::ReadOnly)) { finish("Brak modułu wykonawczego"); return; }
    const auto bwrap = QStandardPaths::findExecutable("bwrap");
    if (bwrap.isEmpty()) { finish("Brak izolacji bubblewrap. Kod nie został uruchomiony."); return; }
    process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    QProcessEnvironment environment;
    environment.insert("PATH","/usr/bin:/bin");
    process->setProcessEnvironment(environment);
    connect(process,&QProcess::readyReadStandardOutput,this,&CellRunner::drain);
    connect(process,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e){
        if (e == QProcess::FailedToStart) stop("Nie można uruchomić izolacji");
    });
    connect(process,&QProcess::finished,this,[this](int code){
        drain();
        if (!process) return;
        discard();
        finish(QString("Proces izolowany zakończony (%1)").arg(code));
    });
    QStringList args{"--unshare-all","--die-with-parent","--new-session","--cap-drop","ALL",
        "--ro-bind","/usr","/usr","--proc","/proc","--dev","/dev","--dir","/etc",

        "--size","67108864","--tmpfs","/tmp","--dir","/tmp/work","--chdir","/tmp/work",
        "--setenv","HOME","/tmp/work","--setenv","LANG","C.UTF-8"};
    for (const auto &name : {"bin","sbin","lib","lib64"}) {
        const QString path = "/" + QString(name);
        if (QFileInfo::exists(path)) args << "--ro-bind" << path << path;
    }
    if (QFileInfo::exists("/etc/alternatives")) args << "--ro-bind" << "/etc/alternatives" << "/etc/alternatives";
    // Distribution Java installations keep runtime configuration under /etc/java-*.
    for (const auto &name : QDir("/etc").entryList({"java-*"}, QDir::Dirs))
        args << "--ro-bind" << "/etc/" + name << "/etc/" + name;
    args << "/usr/bin/prlimit" << "--as=2147483648" << "--fsize=16777216"
         << "--nproc=256" << "--nofile=128" << "--cpu=300" << "--core=0" << "--"
         << "/usr/bin/python3" << "-I" << "-u" << "-c" << QString::fromUtf8(worker.readAll());
    process->start(bwrap,args);
}

void CellRunner::run(QString id, QString language, QString source, bool shared, int seconds) {
    if (busy()) return;
    if (!shared || !persistent) discard();
    persistent = shared && language == "Python";
    current = id;
    clock.start();
    marker = QUuid::createUuid().toByteArray(QUuid::WithoutBraces);
    buffer.clear();
    if (!process) launch();
    if (!process) return;
    QJsonObject request{{"language",language},{"code",source},{"shared",persistent},{"marker",QString::fromLatin1(marker)}};
    process->write(QJsonDocument(request).toJson(QJsonDocument::Compact) + '\n');
    preview.setSingleShot(true);
    preview.disconnect(this);
    connect(&preview,&QTimer::timeout,this,[this]{
        if(!current.isEmpty()) emit progress(current,QString::fromUtf8(buffer),clock.elapsed());
    });
    timer.setSingleShot(true);
    timer.disconnect(this);
    connect(&timer,&QTimer::timeout,this,[this]{ stop("Przekroczono limit czasu"); });
    timer.start(qBound(1,seconds,120)*1000);
}
