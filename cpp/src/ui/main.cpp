#include <QApplication>
#include <QLocale>
#include "main_window.hpp"
#include "core/i18n.hpp"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    // Auto-detect language from system locale
    QString lang = QLocale::system().name(); // e.g. "zh_CN", "en_US"
    if (lang.startsWith("zh")) {
        minesweeper::i18n::setLanguage("zh");
    }

    minesweeper::MainWindow window;
    window.show();
    return app.exec();
}
