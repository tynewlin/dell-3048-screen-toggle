#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSocketNotifier>
#include <QTimer>
#include <QTextStream>

#include <linux/input.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

namespace
{

QString logFilePath()
{
    return QDir::home().filePath(QStringLiteral(".local/state/dell-3048-screen-toggle.log"));
}

void messageHandler(QtMsgType type, const QMessageLogContext &, const QString &message)
{
    Q_UNUSED(type);

    const QString line = QDateTime::currentDateTime().toString(Qt::ISODateWithMs)
        + QStringLiteral(" ") + message;
    const QString path = logFilePath();
    QDir().mkpath(QFileInfo(path).absolutePath());

    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        QTextStream stream(&file);
        stream << line << Qt::endl;
    }

    std::fprintf(stderr, "%s\n", line.toLocal8Bit().constData());
}

QStringList dellAioEventDevices()
{
    QStringList devices;
    const QDir inputDirectory(QStringLiteral("/sys/class/input"));
    const QStringList eventEntries = inputDirectory.entryList(
        {QStringLiteral("event*")}, QDir::AllEntries | QDir::NoDotAndDotDot);

    for (const QString &entry : eventEntries) {
        QFile nameFile(inputDirectory.filePath(entry + QStringLiteral("/device/name")));
        if (!nameFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
            continue;
        }

        if (QString::fromLocal8Bit(nameFile.readAll()).trimmed()
            == QStringLiteral("Dell AIO WMI hotkeys")) {
            devices.append(QStringLiteral("/dev/input/") + entry);
        }
    }

    return devices;
}

bool queryDisplayOff()
{
    QProcess process;
    process.setProgram(QStringLiteral("kscreen-doctor"));
    process.setArguments({QStringLiteral("--dpms"), QStringLiteral("show")});
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start();

    if (!process.waitForStarted(2000) || !process.waitForFinished(3000)) {
        process.kill();
        process.waitForFinished();
        qWarning() << "Could not read the current display power state; assuming on.";
        return false;
    }

    const QString output = QString::fromLocal8Bit(process.readAll());
    bool sawDisplay = false;
    bool anyDisplayOff = false;
    for (const QString &line : output.split(QLatin1Char('\n'))) {
        if (!line.startsWith(QStringLiteral("dpms mode for screen "))) {
            continue;
        }
        sawDisplay = true;
        anyDisplayOff = anyDisplayOff || line.trimmed().endsWith(QStringLiteral(": off"));
    }

    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0 || !sawDisplay) {
        qWarning().noquote() << "Could not determine the current display power state; assuming on."
                             << output.trimmed();
        return false;
    }

    return anyDisplayOff;
}

void requestDisplayPower(QCoreApplication *app, const QString &keyName, bool turnOff)
{
    qInfo().noquote() << "Received Dell button event:" << keyName
                      << (turnOff ? "— requesting display power off." : "— requesting display power on.");

    auto *process = new QProcess(app);
    process->setProgram(QStringLiteral("kscreen-doctor"));
    process->setArguments({QStringLiteral("--dpms"), turnOff ? QStringLiteral("off") : QStringLiteral("on")});
    process->setProcessChannelMode(QProcess::MergedChannels);

    QObject::connect(process, &QProcess::errorOccurred, app,
                     [process](QProcess::ProcessError error) {
        Q_UNUSED(error);
        qWarning().noquote() << "Could not run kscreen-doctor:" << process->errorString();
        process->deleteLater();
    });
    QObject::connect(process,
                     qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                     app,
                     [process](int exitCode, QProcess::ExitStatus exitStatus) {
        const QByteArray output = process->readAll();
        if (!output.trimmed().isEmpty()) {
            qInfo().noquote() << output.trimmed();
        }
        if (exitStatus == QProcess::NormalExit && exitCode == 0) {
            qInfo() << "Display power request completed.";
        } else {
            qWarning() << "kscreen-doctor exited with code" << exitCode;
        }
        process->deleteLater();
    });
    process->start();
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication::setApplicationName(QStringLiteral("dell-3048-screen-toggle"));
    QCoreApplication app(argc, argv);

    if (::geteuid() == 0) {
        std::fprintf(stderr,
                     "Do not run this helper with sudo; grant the logged-in user access to the Dell WMI input device.\n");
        return 1;
    }

    if (app.arguments().contains(QStringLiteral("--background"))) {
        QStringList childArguments = app.arguments().mid(1);
        childArguments.removeAll(QStringLiteral("--background"));
        if (!QProcess::startDetached(QCoreApplication::applicationFilePath(), childArguments)) {
            std::fprintf(stderr, "Could not start the helper in the background.\n");
            return 1;
        }
        return 0;
    }

    qInstallMessageHandler(messageHandler);

    bool displayIsOff = queryDisplayOff();
    qInfo() << "Initial display power state:" << (displayIsOff ? "off" : "on");

    bool buttonArmed = true;
    bool togglePending = false;
    QString pendingKeyName;
    QTimer debounceButton;
    debounceButton.setSingleShot(true);
    QTimer rearmButton;
    rearmButton.setSingleShot(true);
    QObject::connect(&rearmButton, &QTimer::timeout, &app, [&buttonArmed] {
        buttonArmed = true;
    });
    QObject::connect(&debounceButton, &QTimer::timeout, &app,
                     [&app, &displayIsOff, &togglePending, &pendingKeyName] {
        if (!togglePending) {
            return;
        }
        togglePending = false;
        displayIsOff = !displayIsOff;
        requestDisplayPower(&app, pendingKeyName, displayIsOff);
        pendingKeyName.clear();
    });

    const QStringList devices = dellAioEventDevices();
    if (devices.isEmpty()) {
        qCritical() << "No Dell AIO WMI input device found at /sys/class/input.";
        return 1;
    }

    int openDevices = 0;
    for (const QString &device : devices) {
        const QByteArray nativePath = QFile::encodeName(device);
        const int fd = ::open(nativePath.constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) {
            qWarning().noquote() << "Cannot read" << device << ":" << std::strerror(errno);
            continue;
        }

        auto *notifier = new QSocketNotifier(fd, QSocketNotifier::Read, &app);
        QObject::connect(notifier, &QSocketNotifier::activated, &app,
                         [fd, notifier, &app, &displayIsOff, &buttonArmed, &togglePending,
                          &pendingKeyName, &debounceButton, &rearmButton](QSocketDescriptor, QSocketNotifier::Type) {
            input_event events[16];
            for (;;) {
                const ssize_t bytes = ::read(fd, events, sizeof(events));
                if (bytes < 0 && errno == EINTR) {
                    continue;
                }
                if (bytes < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                    return;
                }
                if (bytes <= 0) {
                    qWarning() << "Dell AIO input device stopped sending events.";
                    notifier->setEnabled(false);
                    ::close(fd);
                    return;
                }

                const qsizetype count = bytes / qsizetype(sizeof(input_event));
                for (qsizetype i = 0; i < count; ++i) {
                    const input_event &event = events[i];
                    if (event.type != EV_KEY) {
                        continue;
                    }

                    QString keyName;
                    if (event.code == KEY_DISPLAYTOGGLE) {
                        keyName = QStringLiteral("KEY_DISPLAYTOGGLE (431)");
                    } else if (event.code == KEY_SWITCHVIDEOMODE) {
                        keyName = QStringLiteral("KEY_SWITCHVIDEOMODE (227)");
                    } else if (event.value == 1) {
                        qInfo() << "Dell WMI key press with event code" << event.code;
                    }

                    if (keyName.isEmpty()) {
                        continue;
                    }

                    if (event.value == 1 && buttonArmed && !togglePending) {
                        buttonArmed = false;
                        togglePending = true;
                        pendingKeyName = keyName;
                    }

                    if (togglePending) {
                        // Wait briefly after the input stream settles so a
                        // duplicate WMI event cannot immediately reverse the
                        // requested DPMS state.
                        debounceButton.start(300);
                    }

                    // Some Dell firmware repeats this WMI event as fresh
                    // presses while held, rather than as EV_KEY value 2.
                    // Re-arm only after the input stream goes quiet.
                    rearmButton.start(800);
                }
            }
        });

        ++openDevices;
        qInfo().noquote() << "Listening for Dell display-button events on" << device;
    }

    if (openDevices == 0) {
        qCritical() << "Could not open the Dell WMI input device. Check read access to /dev/input/event* for this logged-in user.";
        return 1;
    }

    qInfo() << "Helper is running without a Wayland window. Press the Dell display button to request screen off.";
    return app.exec();
}
