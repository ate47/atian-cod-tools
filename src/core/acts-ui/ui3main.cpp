#include <ui_includes.hpp>
#include <acts_api/internal.h>
#include <acts_api/internal_ui.h>
#include <core/actsinfo.hpp>
#include <core/shared_cfg_data.hpp>
#include <QApplication>
#include <QWidget>
#include <QFile>
#include <MainWindow.h>
#include <config_ui.hpp>
#include <mcp_ui.hpp>
#include <http_server_ui.hpp>
#include <platform/platform_windows.hpp>
#include <QMessageBox>

namespace {
    static MainWindow* mainWindow{};

    void ActsQTMessageHandler(QtMsgType type, const QMessageLogContext& context, const QString& msg) {
        core::logs::loglevel lvl;
        switch (type) {
        case QtDebugMsg:
            lvl = core::logs::LVL_DEBUG;
            break;
        case QtInfoMsg:
            lvl = core::logs::LVL_INFO;
            break;
        case QtWarningMsg:
            lvl = core::logs::LVL_WARNING;
            break;
        case QtCriticalMsg:
        case QtFatalMsg:
        default:
            lvl = core::logs::LVL_ERROR;
            break;
        }

        if (!HAS_LOG_LEVEL(lvl)) {
            return;
        }

        QByteArray localMsg{ msg.toLocal8Bit() };

        const char* category;

        if (context.category) {
            char* pcat = utils::va("QT/%s", context.category);
            utils::MapString(pcat + 3, [](char c) -> char { return c == '.' ? ':' : c; });
            category = pcat;
        } else {
            category = "QT/default";
        }
        core::logs::log(lvl, category, context.line, localMsg.constData());
    }
} // namespace

MainWindow* GetMainWindow() { return mainWindow; }

UI3MdiArea* GetMainArea() { return mainWindow->GetMdiArea(); }

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    return TRUE; // ignore
}

int MainActsUI(int argc, const char** argv) {
    core::shared_cfg::SetSharedConfigPtr(GetActsSharedConfig());
    // load acts api data
    int r{ InitActsAPI(false, &argc, (const char***)&argv, core::actsinfo::BUILD_VERSION_ID) };
    if (r) {
        platform::InfoMessageBox(
            "ACTS API Error",
            "Failed to initialize ACTS API! Check the acts-ui.logs for more information.",
            false,
            true
        );
        return r;
    }
    if (core::logs::getlevel() <= core::logs::LVL_TRACE) {
        // logs from QT are really verbose, so we only enable them if we're in trace mode
        QLoggingCategory::setFilterRules(
            "qt.core.library\n"
            //"qt.*=true\n"
        );
    }

    ui3::config::SyncConfigVals();

    qInstallMessageHandler(ActsQTMessageHandler);

    qCDebug(lcActs) << "Starting acts-ui3 " << core::actsinfo::VERSION << " with QT " QT_VERSION_STR << "("
                    << QT_VERSION << ", q" << qVersion() << ") mscv version" << _MSC_VER;

    std::filesystem::path workDir{ utils::GetProgDir() / "platforms" };
    std::string workDirStr{ workDir.string() };

    const char* argv2[]{ argv[0], "--platformpluginpath", workDirStr.data() };
    int argc2 = ACTS_ARRAYSIZE(argv2);
    QApplication app{ argc2, (char**)argv2 };

    QFile file(":/theme.qss");
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        app.setStyleSheet(file.readAll());
    }

    MainWindow window;
    mainWindow = &window;
    window.show();
    window.setWindowTitle(QString::asprintf("Atian Tools (%s)", core::actsinfo::VERSION));

    if (argc) {
        for (size_t i = 1; i < argc; i++) {
            window.OpenFile(argv[i]);
        }
    }

    ui3::mcp::RegisterTools();

    if (cfgHttpServerEnabled) {
        ui3::http_server::Start(); // the error is logged and available in the MCP widget
    }

    int exitCode{ app.exec() };

    ui3::http_server::Stop();
    ui3::mcp::UnregisterTools();
    return exitCode;
}
