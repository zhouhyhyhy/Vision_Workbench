#include "domain/JobStatus.h"
#include "domain/RecognitionRecord.h"
#include "ui/MainWindow.h"

#include <QApplication>
#include <QMetaType>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    qRegisterMetaType<RecognitionRecord>("RecognitionRecord");
    qRegisterMetaType<JobStatus>("JobStatus");

    MainWindow window;
    window.show();
    return app.exec();
}
