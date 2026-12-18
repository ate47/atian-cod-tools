#include <ui_includes.hpp>
#include "mcp_ui.hpp"
#include <tools_ui.hpp>
#include <acts_api/mcp.h>
#include <QBuffer>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMdiSubWindow>
#include <QPixmap>

namespace ui3::mcp {
    namespace {
        constexpr const char* WINDOW_ID_PROPERTY = "mcpWindowId";
        constexpr const char* MCP_CATEGORY = "ui";
        constexpr int MAX_WINDOW_SIZE = 8192;

        const char* WINDOW_SCHEMA_PROP =
            R"("window":{"type":["integer","string"],"description":"Window id or title, see ui_list_windows"})";
        const char* OPTIONAL_WINDOW_SCHEMA_PROP =
            R"("window":{"type":["integer","string"],"description":"Window id or title, see ui_list_windows. If not set, the full application window"})";

        std::vector<ActsHandle> handles{};
        uint64_t nextWindowId{ 1 };

        QJsonObject ParseArgs(const char* arguments) {
            if (!arguments) {
                return {};
            }
            return QJsonDocument::fromJson(QByteArray{ arguments }).object();
        }

        // set the error of the result and return the error status
        ActsStatus Fail(ActsAPIMcp_Result* result, const QString& message) {
            QByteArray utf8{ message.toUtf8() };
            ActsAPIMcp_Result_SetError(result, utf8.constData());
            return ACTS_STATUS_ERROR;
        }

        ActsStatus ReplyJson(ActsAPIMcp_Result* result, const QJsonValue& value) {
            QJsonDocument doc{};
            if (value.isArray()) {
                doc = QJsonDocument{ value.toArray() };
            } else {
                doc = QJsonDocument{ value.toObject() };
            }
            QByteArray json{ doc.toJson(QJsonDocument::Compact) };
            ActsAPIMcp_Result_AddText(result, json.constData());
            return ACTS_STATUS_OK;
        }

        // the id is assigned the first time the window is seen
        uint64_t GetWindowId(QMdiSubWindow* sub) {
            QVariant id{ sub->property(WINDOW_ID_PROPERTY) };
            if (!id.isValid()) {
                sub->setProperty(WINDOW_ID_PROPERTY, QVariant::fromValue<qulonglong>(nextWindowId++));
                id = sub->property(WINDOW_ID_PROPERTY);
            }
            return id.toULongLong();
        }

        QJsonObject DescribeWindow(QMdiSubWindow* sub) {
            QJsonObject obj{};
            obj["id"] = (qint64)GetWindowId(sub);
            obj["title"] = sub->windowTitle();
            obj["class"] = sub->widget() ? QString::fromUtf8(sub->widget()->metaObject()->className()) : QString{};
            obj["width"] = sub->width();
            obj["height"] = sub->height();
            obj["active"] = sub == GetMainArea()->activeSubWindow();
            return obj;
        }

        // no window given, the tool targets the full application window
        bool IsFullWindow(const QJsonObject& args) {
            return args.value("window").isUndefined() || args.value("window").isNull();
        }

        // find a window by id or title, the error is set in the result
        QMdiSubWindow* FindWindow(const QJsonObject& args, ActsAPIMcp_Result* result) {
            QJsonValue value{ args.value("window") };
            QList<QMdiSubWindow*> windows{ GetMainArea()->subWindowList() };

            if (value.isDouble()) {
                for (QMdiSubWindow* sub : windows) {
                    if ((qint64)GetWindowId(sub) == (qint64)value.toDouble()) {
                        return sub;
                    }
                }
                Fail(result, QString("Unknown window id %1").arg((qint64)value.toDouble()));
                return nullptr;
            }
            if (!value.isString()) {
                Fail(result, "Missing 'window' argument (id or title)");
                return nullptr;
            }

            QString title{ value.toString() };
            QList<QMdiSubWindow*> matches{};
            for (QMdiSubWindow* sub : windows) {
                if (sub->windowTitle().compare(title, Qt::CaseInsensitive) == 0) {
                    return sub;
                }
                if (sub->windowTitle().contains(title, Qt::CaseInsensitive)) {
                    matches.append(sub);
                }
            }
            if (matches.size() == 1) {
                return matches.first();
            }
            if (matches.isEmpty()) {
                Fail(result, QString("No window matching '%1'").arg(title));
            } else {
                Fail(result, QString("%1 windows match '%2', use the id").arg(matches.size()).arg(title));
            }
            return nullptr;
        }

        ActsStatus ToolListTools(const char* arguments, ActsAPIMcp_Result* result, void* ud) {
            QJsonArray list{};
            for (tools::AbstractUITool* tool : tools::GetTools()) {
                QJsonObject obj{};
                obj["id"] = QString::fromUtf8(tool->id);
                obj["name"] = QString::fromUtf8(tool->name);
                if (tool->path) {
                    obj["menu"] = QString::fromUtf8(tool->path);
                }
                obj["supportsFile"] = tool->SupportFileOpen();
                obj["allowMultiple"] = tool->allowDupe;
                list.append(obj);
            }
            return ReplyJson(result, list);
        }

        ActsStatus ToolListWindows(const char* arguments, ActsAPIMcp_Result* result, void* ud) {
            QJsonArray list{};
            for (QMdiSubWindow* sub : GetMainArea()->subWindowList()) {
                list.append(DescribeWindow(sub));
            }
            return ReplyJson(result, list);
        }

        ActsStatus ToolOpenTool(const char* arguments, ActsAPIMcp_Result* result, void* ud) {
            QJsonObject args{ ParseArgs(arguments) };
            QString id{ args.value("tool").toString() };
            if (id.isEmpty()) {
                return Fail(result, "Missing 'tool' argument, see ui_list_tools");
            }
            QByteArray idUtf8{ id.toUtf8() };
            tools::AbstractUITool* tool{ tools::FindTool(idUtf8.constData()) };
            if (!tool) {
                return Fail(result, QString("Unknown tool '%1', see ui_list_tools").arg(id));
            }

            QString file{ args.value("file").toString() };
            if (!file.isEmpty() && !tool->SupportFileOpen()) {
                return Fail(result, QString("The tool '%1' can't open files").arg(id));
            }

            QList<QMdiSubWindow*> before{ GetMainArea()->subWindowList() };
            if (file.isEmpty()) {
                tool->Activate();
            } else {
                tool->OpenFile(file);
            }

            // the new window, or the existing one raised by the tool
            QMdiSubWindow* opened{ nullptr };
            for (QMdiSubWindow* sub : GetMainArea()->subWindowList()) {
                if (!before.contains(sub)) {
                    opened = sub;
                    break;
                }
            }
            if (!opened) {
                opened = GetMainArea()->activeSubWindow();
            }
            if (!opened) {
                return Fail(result, "The tool didn't open any window");
            }
            return ReplyJson(result, DescribeWindow(opened));
        }

        ActsStatus ToolScreenshot(const char* arguments, ActsAPIMcp_Result* result, void* ud) {
            QJsonObject args{ ParseArgs(arguments) };
            QWidget* target{ nullptr };
            QString title{};

            if (IsFullWindow(args)) {
                // no window, the full window of the application (without the frame of the system)
                target = GetMainArea()->window();
                target->raise();
                target->activateWindow();
                title = target->windowTitle();
            } else {
                QMdiSubWindow* sub{ FindWindow(args, result) };
                if (!sub) {
                    return ACTS_STATUS_ERROR;
                }

                // select the window, an inactive window has a disabled title bar
                GetMainArea()->setActiveSubWindow(sub);
                sub->raise();
                sub->repaint();

                // the content only, without the title bar
                bool contentOnly{ args.value("contentOnly").toBool(false) };
                target = contentOnly && sub->widget() ? sub->widget() : sub;
                title = sub->windowTitle();
            }
            QPixmap pixmap{ target->grab() };
            if (pixmap.isNull()) {
                return Fail(result, "Can't grab the window");
            }

            QByteArray png{};
            QBuffer buffer{ &png };
            buffer.open(QIODevice::WriteOnly);
            if (!pixmap.save(&buffer, "PNG")) {
                return Fail(result, "Can't encode the screenshot");
            }

            QString output{ args.value("output").toString() };
            QString message{ QString("%1 (%2x%3)").arg(title).arg(pixmap.width()).arg(pixmap.height()) };
            if (!output.isEmpty()) {
                // only png files in an existing directory
                QFileInfo info{ output };
                if (info.suffix().compare("png", Qt::CaseInsensitive) != 0) {
                    return Fail(result, "The output file must be a .png file");
                }
                if (!info.dir().exists()) {
                    return Fail(result, QString("The directory of '%1' doesn't exist").arg(output));
                }
                if (!pixmap.save(output, "PNG")) {
                    return Fail(result, QString("Can't write '%1'").arg(output));
                }
                message += QString(", saved into %1").arg(info.absoluteFilePath());
            }

            ActsAPIMcp_Result_AddImage(result, png.constData(), (size_t)png.size(), "image/png");
            QByteArray text{ message.toUtf8() };
            ActsAPIMcp_Result_AddText(result, text.constData());
            return ACTS_STATUS_OK;
        }

        ActsStatus ToolResizeWindow(const char* arguments, ActsAPIMcp_Result* result, void* ud) {
            QJsonObject args{ ParseArgs(arguments) };
            QMdiSubWindow* sub{ nullptr };
            if (!IsFullWindow(args)) {
                sub = FindWindow(args, result);
                if (!sub) {
                    return ACTS_STATUS_ERROR;
                }
            }
            int width{ args.value("width").toInt(0) };
            int height{ args.value("height").toInt(0) };
            if (width <= 0 || height <= 0 || width > MAX_WINDOW_SIZE || height > MAX_WINDOW_SIZE) {
                return Fail(result, QString("'width' and 'height' must be between 1 and %1").arg(MAX_WINDOW_SIZE));
            }
            if (sub) {
                sub->resize(width, height);
                return ReplyJson(result, DescribeWindow(sub));
            }

            // the full application window, a maximized window can't be resized
            QWidget* window{ GetMainArea()->window() };
            if (window->isMaximized() || window->isFullScreen()) {
                window->showNormal();
            }
            window->resize(width, height);
            QJsonObject obj{};
            obj["title"] = window->windowTitle();
            obj["width"] = window->width();
            obj["height"] = window->height();
            return ReplyJson(result, obj);
        }

        ActsStatus ToolCloseWindow(const char* arguments, ActsAPIMcp_Result* result, void* ud) {
            QJsonObject args{ ParseArgs(arguments) };
            QMdiSubWindow* sub{ FindWindow(args, result) };
            if (!sub) {
                return ACTS_STATUS_ERROR;
            }
            QString title{ sub->windowTitle() };
            sub->close();
            QByteArray text{ QString("Closed '%1'").arg(title).toUtf8() };
            ActsAPIMcp_Result_AddText(result, text.constData());
            return ACTS_STATUS_OK;
        }

        void
        Register(const char* name, const char* description, const QByteArray& schema, ActsAPIMcp_ToolHandler handler) {
            ActsAPIMcp_ToolDef def{};
            def.structSize = sizeof(def);
            def.name = name;
            def.category = MCP_CATEGORY;
            def.description = description;
            def.inputSchema = schema.isEmpty() ? nullptr : schema.constData();
            def.handler = handler;
            ActsHandle handle{ ActsAPIMcp_RegisterTool(&def) };
            if (IS_ACTS_HANDLE_VALID(handle)) {
                handles.push_back(handle);
            } else {
                LOG_ERROR("Can't register the MCP tool {}: {}", name, ActsGetAPILastMessage());
            }
        }
    } // namespace

    void RegisterTools() {
        if (!handles.empty()) {
            return;
        }
        QByteArray windowSchema{ QByteArray{ R"({"type":"object","properties":{)" } + WINDOW_SCHEMA_PROP +
                                 R"(},"required":["window"]})" };

        Register("ui_list_tools", "List the tools (widgets) the UI can open", {}, ToolListTools);
        Register("ui_list_windows", "List the open windows of the UI", {}, ToolListWindows);
        Register(
            "ui_open_tool",
            "Open a tool of the UI, and return its window",
            R"({"type":"object","properties":{"tool":{"type":"string","description":"Tool id, see ui_list_tools"},"file":{"type":"string","description":"Optional file to open with the tool"}},"required":["tool"]})",
            ToolOpenTool
        );
        Register(
            "ui_screenshot",
            "Take a screenshot (png image) of a window of the UI, or of the full application window if no window is "
            "given",
            QByteArray{ R"({"type":"object","properties":{)" } + OPTIONAL_WINDOW_SCHEMA_PROP +
                R"(,"contentOnly":{"type":"boolean","description":"Only the content of the window, without the title bar"},"output":{"type":"string","description":"Optional .png file to write, the directory must exist"}}})",
            ToolScreenshot
        );
        Register(
            "ui_resize_window",
            "Resize a window of the UI, or the full application window if no window is given",
            QByteArray{ R"({"type":"object","properties":{)" } + OPTIONAL_WINDOW_SCHEMA_PROP +
                R"(,"width":{"type":"integer"},"height":{"type":"integer"}},"required":["width","height"]})",
            ToolResizeWindow
        );
        Register("ui_close_window", "Close a window of the UI", windowSchema, ToolCloseWindow);
    }

    void UnregisterTools() {
        for (ActsHandle handle : handles) {
            ActsAPICloseHandle(handle);
        }
        handles.clear();
    }
} // namespace ui3::mcp
