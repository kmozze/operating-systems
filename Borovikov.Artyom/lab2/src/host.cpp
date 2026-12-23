#include <sys/wait.h>
#include <unistd.h>
#include <QApplication>
#include <QTimer>
#include <csignal>
#include <cstdlib>

#include "goat.h"
#include "log.h"
#include "window.h"

namespace {

volatile std::sig_atomic_t gTerminate = 0;

void onTerminate(int) { gTerminate = 1; }

} // namespace

int main(int argc, char **argv)
{
    openLog();
    std::signal(SIGPIPE, SIG_IGN);

    SharedSync *sync = nullptr;
    try {
        sync = createSharedSync();
    } catch (const std::exception &e) {
        LOG_ERROR_MSG("%s", e.what());
        return EXIT_FAILURE;
    }

    // fork до создания QApplication: у процесса ещё нет потоков Qt.
    const pid_t hostId = getpid();
    const pid_t child = fork();
    if (child < 0) {
        LOG_ERROR_MSG("fork: %s", std::strerror(errno));
        destroySharedSync(sync);
        return EXIT_FAILURE;
    }
    if (child == 0)
        _exit(runGoat(*sync, hostId));

    int rc = EXIT_SUCCESS;
    {
        QApplication app(argc, argv);
        // По SIGINT/SIGTERM закрываемся штатно, чтобы удалить файлы и очереди.
        std::signal(SIGINT, onTerminate);
        std::signal(SIGTERM, onTerminate);

        Window window(*sync, hostId);
        window.show();

        QTimer timer;
        QObject::connect(&timer, &QTimer::timeout, &app, [&app] {
            if (gTerminate)
                app.quit();
        });
        timer.start(200);
        rc = app.exec();
    }

    int status = 0;
    if (waitpid(child, &status, 0) == child)
        LOG_INFO_MSG("козлёнок завершился, статус %d", status);
    destroySharedSync(sync);
    return rc;
}
