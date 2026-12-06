#include "domain/JobStatus.h"
#include "domain/RecognitionRecord.h"
#include "ui/MainWindow.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDateTime>
#include <QMetaType>

#include <cstdio>
#include <share.h>   // _fsopen / _SH_DENYWR
#include "domain/LifetimeProbe.h"

namespace {
// Learning aid for stages 1-3: shutdown logs disappear with the window, so
// mirror every qDebug/qWarning into a file next to the exe.
// Remove this once the shutdown protocol is trusted.
void fileMessageHandler(QtMsgType type, const QMessageLogContext&, const QString& msg)
{
    static const QByteArray path =
        (QCoreApplication::applicationDirPath() + QStringLiteral("/vision-workbench.log")).toLocal8Bit();
    static FILE* file = nullptr;
    static bool tried = false;
    if (!tried) {
        tried = true;
        // _SH_DENYWR: keep writing exclusively, but let other processes read
        // the file while the app is running (tail it, grep it from a script).
        file = _fsopen(path.constData(), "a", _SH_DENYWR);
    }

    const char* level = "INFO";
    switch (type) {
    case QtDebugMsg:
        level = "DEBUG";
        break;
    case QtInfoMsg:
        level = "INFO";
        break;
    case QtWarningMsg:
        level = "WARN";
        break;
    case QtCriticalMsg:
        level = "ERROR";
        break;
    case QtFatalMsg:
        level = "FATAL";
        break;
    }

    const QByteArray line = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz")).toUtf8()
                          + " [" + level + "] " + msg.toUtf8() + "\n";
    if (file) {
        std::fwrite(line.constData(), 1, static_cast<size_t>(line.size()), file);
        std::fflush(file);   // flush per line so a crash or exit does not lose it
    }

    // Mirror to stderr so a console / PowerShell run still shows logs live.
    // Installing any handler replaces Qt's default one, so without this the
    // log would only exist in the file.
    std::fwrite(line.constData(), 1, static_cast<size_t>(line.size()), stderr);
    std::fflush(stderr);
}
}  // namespace

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    qInstallMessageHandler(fileMessageHandler);

    qRegisterMetaType<RecognitionRecord>("RecognitionRecord");
    qRegisterMetaType<JobStatus>("JobStatus");

	int rc = 0;

	{
		MainWindow window;
		window.show();
		rc = app.exec();
	}   // ← ~MainWindow 在这里，worker 的 dtor 也在这里

	// 此刻所有带探针的对象都该没了
	const int live = LifetimeProbe::liveCount();
	if (live != 0) {
		qWarning() << "LEAK: live objects at exit =" << live;
		if (rc == 0) rc = 1;      // 让脚本/CI 能看出来
	}
	return rc;
}
