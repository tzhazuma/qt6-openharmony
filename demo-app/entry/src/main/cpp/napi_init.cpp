// Qt 6.8.3 OpenHarmony demo: NAPI bridge that boots Qt on the ArkTS main thread, loads the
// cross-built `ohos` QPA platform plugin (`libqohos.so`), and drives QPainter rendering into
// the ArkUI XComponent's OHNativeWindow.
//
// Threading / event-loop model: ArkTS and the XComponent native callbacks both live on the
// OHOS main thread, and this NAPI module never blocks it (no QApplication::exec()). Qt's event
// queue is pumped from ArkTS via the exported `pump()` function called by a 16 ms interval in
// EntryAbility. XComponent surface/touch/mouse/key events arrive through the Qt QPA plugin's
// registered callbacks (qt_ohos_attach_xcomponent) and are processed by the next `pump()`.

#include "napi/native_api.h"

#include <ace/xcomponent/native_interface_xcomponent.h>
#include <hilog/log.h>

#include <QtCore/QCoreApplication>
#include <QtCore/QElapsedTimer>
#include <QtCore/QEventLoop>
#include <QtCore/QFile>
#include <QtCore/QMetaObject>
#include <QtCore/QString>
#include <QtCore/QTimer>
#include <QtGui/QBackingStore>
#include <QtGui/QFontDatabase>
#include <QtGui/QGuiApplication>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QScreen>
#include <QtGui/QWindow>
#ifdef QT_DEMO_HAVE_WIDGETS
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>
#endif

#include "demo_scene.h"

#include <dlfcn.h>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

namespace {

constexpr unsigned int kLogDomain = 0xD006;

void LogInfo(const char *msg)
{
    OH_LOG_Print(LOG_APP, LOG_INFO, kLogDomain, "QtDemo", "%{public}s", msg);
}

void LogInfo(const std::string &msg)
{
    LogInfo(msg.c_str());
}

void LogError(const std::string &msg)
{
    OH_LOG_Print(LOG_APP, LOG_ERROR, kLogDomain, "QtDemo", "%{public}s", msg.c_str());
}

std::string OwnDirectory()
{
    Dl_info info{};
    if (dladdr(reinterpret_cast<void *>(&OwnDirectory), &info) != 0 && info.dli_fname)
        return fs::path(info.dli_fname).parent_path().string();
    return std::string();
}

bool CopyFileIfChanged(const fs::path &src, const fs::path &dst)
{
    std::error_code ec;
    const auto srcSize = fs::file_size(src, ec);
    if (ec)
        return false;
    const auto dstSize = fs::file_size(dst, ec);
    if (!ec && dstSize == srcSize)
        return true;

    fs::create_directories(dst.parent_path(), ec);
    if (ec)
        return false;
    fs::copy_file(src, dst, fs::copy_options::overwrite_existing, ec);
    if (!ec)
        return true;

    const QString qsrc = QString::fromStdString(src.string());
    const QString qdst = QString::fromStdString(dst.string());
    QFile::remove(qdst);
    return QFile::copy(qsrc, qdst);
}

std::string JsonEscape(const std::string &in)
{
    std::string out;
    out.reserve(in.size() + 16);
    for (char c : in) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (static_cast<unsigned char>(c) < 0x20)
                out += ' ';
            else
                out += c;
        }
    }
    return out;
}

std::string ReadNapiString(napi_env env, napi_value value)
{
    size_t len = 0;
    if (napi_get_value_string_utf8(env, value, nullptr, 0, &len) != napi_ok)
        return std::string();
    std::string s(len, '\0');
    size_t copied = 0;
    napi_get_value_string_utf8(env, value, s.data(), len + 1, &copied);
    s.resize(copied);
    return s;
}

napi_value MakeNapiString(napi_env env, const std::string &s)
{
    napi_value out = nullptr;
    napi_create_string_utf8(env, s.c_str(), s.size(), &out);
    return out;
}

// ---------------------------------------------------------------------------------------------
// Widget backend (libQt6Widgets): a top-level QWidget painting the scene with QPainter.
// ---------------------------------------------------------------------------------------------
#ifdef QT_DEMO_HAVE_WIDGETS

class DemoWidget : public QWidget
{
public:
    explicit DemoWidget(DemoScene *scene, QWidget *parent = nullptr)
        : QWidget(parent), m_scene(scene)
    {
        setAttribute(Qt::WA_OpaquePaintEvent, true);
        setAttribute(Qt::WA_NoSystemBackground, true);
        setMouseTracking(true);
        m_clock.start();
        m_lastNs = m_clock.nsecsElapsed();
        auto *timer = new QTimer(this);
        QObject::connect(timer, &QTimer::timeout, this, [this]() { advance(); });
        timer->start(16);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        m_scene->paint(p, QSizeF(width(), height()));
        m_scene->reportPaint();
    }

    void mousePressEvent(QMouseEvent *ev) override
    {
        m_scene->pointerPress(ev->position());
        update();
    }

    void mouseMoveEvent(QMouseEvent *ev) override
    {
        m_scene->pointerMove(ev->position());
        update();
    }

    void mouseReleaseEvent(QMouseEvent *ev) override
    {
        m_scene->pointerRelease(ev->position());
        update();
    }

    void keyPressEvent(QKeyEvent *ev) override
    {
        if (ev->key() == Qt::Key_Space) {
            m_scene->togglePause();
            update();
        } else if (ev->key() == Qt::Key_R) {
            m_scene->reset();
            update();
        } else {
            QWidget::keyPressEvent(ev);
        }
    }

private:
    void advance()
    {
        const qint64 now = m_clock.nsecsElapsed();
        qreal dt = qreal(now - m_lastNs) / 1.0e9;
        m_lastNs = now;
        m_scene->tick(dt);
        update();
    }

    DemoScene *m_scene = nullptr;
    QElapsedTimer m_clock;
    qint64 m_lastNs = 0;
};

#else // !QT_DEMO_HAVE_WIDGETS

// ---------------------------------------------------------------------------------------------
// QWindow + QBackingStore backend (libQt6Gui only): classic raster window.
// ---------------------------------------------------------------------------------------------
class DemoWindow : public QWindow
{
public:
    explicit DemoWindow(DemoScene *scene)
        : m_scene(scene)
    {
        setSurfaceType(QSurface::RasterSurface);
        m_backing = new QBackingStore(this);
        m_clock.start();
        m_lastNs = m_clock.nsecsElapsed();
        auto *timer = new QTimer(this);
        QObject::connect(timer, &QTimer::timeout, this, [this]() { advance(); });
        timer->start(16);
    }

protected:
    bool event(QEvent *e) override
    {
        switch (e->type()) {
        case QEvent::Expose:
            if (isExposed())
                paintNow();
            return true;
        case QEvent::Resize:
            m_backing->resize(size());
            if (isExposed())
                paintNow();
            return true;
        default:
            break;
        }
        return QWindow::event(e);
    }

    void mousePressEvent(QMouseEvent *ev) override
    {
        m_scene->pointerPress(ev->position());
        if (isExposed())
            paintNow();
    }

    void mouseMoveEvent(QMouseEvent *ev) override
    {
        m_scene->pointerMove(ev->position());
        if (isExposed())
            paintNow();
    }

    void mouseReleaseEvent(QMouseEvent *ev) override
    {
        m_scene->pointerRelease(ev->position());
        if (isExposed())
            paintNow();
    }

    void keyPressEvent(QKeyEvent *ev) override
    {
        if (ev->key() == Qt::Key_Space) {
            m_scene->togglePause();
            paintNow();
        } else if (ev->key() == Qt::Key_R) {
            m_scene->reset();
            paintNow();
        } else {
            QWindow::keyPressEvent(ev);
        }
    }

private:
    void advance()
    {
        const qint64 now = m_clock.nsecsElapsed();
        qreal dt = qreal(now - m_lastNs) / 1.0e9;
        m_lastNs = now;
        m_scene->tick(dt);
        if (isExposed())
            paintNow();
    }

    void paintNow()
    {
        const QSize s = size();
        if (s.isEmpty())
            return;
        if (m_backing->size() != s)
            m_backing->resize(s);
        QPainter p(m_backing->paintDevice());
        m_scene->paint(p, QSizeF(s));
        p.end();
        m_backing->flush(QRegion(0, 0, s.width(), s.height()), this, QPoint(0, 0));
        m_scene->reportPaint();
    }

    DemoScene *m_scene = nullptr;
    QBackingStore *m_backing = nullptr;
    QElapsedTimer m_clock;
    qint64 m_lastNs = 0;
};

#endif // QT_DEMO_HAVE_WIDGETS

// ---------------------------------------------------------------------------------------------
// Global state
// ---------------------------------------------------------------------------------------------
QCoreApplication *g_app = nullptr;
DemoScene *g_scene = nullptr;
#ifdef QT_DEMO_HAVE_WIDGETS
QWidget *g_widget = nullptr;
#else
QWindow *g_window = nullptr;
#endif
OH_NativeXComponent *g_xcomponent = nullptr;
bool g_started = false;
bool g_attached = false;
std::string g_filesDir;
std::string g_nativeDir;
std::string g_pluginsRoot;
std::string g_pluginsPlatforms;
std::string g_status = "{\"ok\":false,\"error\":\"not started\"}";

bool MaybeAttachXComponent()
{
    if (g_attached || !g_started || !g_xcomponent)
        return g_attached;
    if (!g_app || QGuiApplication::platformName() != QLatin1String("ohos")) {
        LogError("QPA platform is not 'ohos'");
        return false;
    }

    // libqohos.so is already loaded by Qt's QPA plugin loader from the staged directory;
    // grab its exported XComponent attach entry point.
    using AttachFn = int (*)(OH_NativeXComponent *);
    const std::string pluginPath = g_pluginsPlatforms + "/libqohos.so";
    void *handle = dlopen(pluginPath.c_str(), RTLD_NOW | RTLD_NOLOAD);
    if (!handle)
        handle = dlopen(pluginPath.c_str(), RTLD_NOW | RTLD_GLOBAL);
    if (!handle) {
        const char *err = dlerror();
        LogError(std::string("dlopen(libqohos.so) failed: ") + (err ? err : "?"));
        return false;
    }
    AttachFn fn = reinterpret_cast<AttachFn>(dlsym(handle, "qt_ohos_attach_xcomponent"));
    if (!fn) {
        LogError("libqohos.so does not export qt_ohos_attach_xcomponent");
        return false;
    }
    const int rc = fn(g_xcomponent);
    if (rc == 0) {
        g_attached = true;
        LogInfo("XComponent attached to QPA 'ohos' plugin");
    } else {
        LogError("qt_ohos_attach_xcomponent failed rc=" + std::to_string(rc));
    }
    return g_attached;
}

std::string Fail(const std::string &error)
{
    LogError(error);
    g_status = std::string("{\"ok\":false,\"error\":\"") + JsonEscape(error) + "\"}";
    return g_status;
}

std::string StartQt(const std::string &filesDirArg)
{
    if (g_app) {
        // Ability recreated in the same process: reuse the existing QApplication/window.
#ifdef QT_DEMO_HAVE_WIDGETS
        if (g_widget) {
            g_widget->show();
            g_started = true;
            MaybeAttachXComponent();
        }
#else
        if (g_window) {
            g_window->show();
            g_started = true;
            MaybeAttachXComponent();
        }
#endif
        return g_status;
    }

    g_filesDir = filesDirArg;
    if (g_filesDir.empty()) {
        // HarmonyOS stage-model application sandbox default.
        g_filesDir = "/data/storage/el1/base/files";
        LogInfo("filesDir argument was empty; using sandbox default");
    }
    g_nativeDir = OwnDirectory();
    if (g_nativeDir.empty())
        return Fail("cannot determine native library directory via dladdr");
    if (!fs::exists(fs::path(g_nativeDir) / "libqohos.so"))
        return Fail("libqohos.so not found next to NAPI library in " + g_nativeDir);

    // Qt expects QPA plugins in <libraryPath>/platforms/libqohos.so. HAP native libs are
    // installed flat in one directory, so stage the ~200 KB plugin under filesDir.
    g_pluginsRoot = (fs::path(g_filesDir) / "qtplugins").string();
    g_pluginsPlatforms = (fs::path(g_pluginsRoot) / "platforms").string();
    if (!CopyFileIfChanged(fs::path(g_nativeDir) / "libqohos.so",
                           fs::path(g_pluginsPlatforms) / "libqohos.so")) {
        return Fail("failed to stage libqohos.so into " + g_pluginsPlatforms);
    }
    LogInfo("native dir: " + g_nativeDir);
    LogInfo("plugin platforms dir: " + g_pluginsPlatforms);

    qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("ohos"));
    qputenv("QT_QPA_PLATFORM_PLUGIN_PATH", QByteArray::fromStdString(g_pluginsPlatforms));
    qputenv("QT_QPA_FONTDIR", QByteArrayLiteral("/system/fonts"));
    QCoreApplication::addLibraryPath(QString::fromStdString(g_pluginsRoot));

    static int argc = 3;
    static char arg0[] = "qtdemo";
    static char arg1[] = "-platform";
    static char arg2[] = "ohos";
    static char *argv[] = { arg0, arg1, arg2, nullptr };
#ifdef QT_DEMO_HAVE_WIDGETS
    auto *app = new QApplication(argc, argv);
    g_app = app;
#else
    auto *app = new QGuiApplication(argc, argv);
    g_app = app;
#endif

    const QString platformName = QGuiApplication::platformName();
    LogInfo("QGuiApplication created, platform=" + platformName.toStdString());

    g_scene = new DemoScene();
#ifdef QT_DEMO_HAVE_WIDGETS
    g_scene->backendName = QStringLiteral("QWidget");
#else
    g_scene->backendName = QStringLiteral("QWindow + QBackingStore");
#endif
    const QStringList families = QFontDatabase::families();
    if (!families.isEmpty())
        g_scene->fontFamily = families.value(0);
    LogInfo("font families=" + std::to_string(families.size())
            + " first=" + g_scene->fontFamily.toStdString());

    const QSize initialSize(1080, 2340);
#ifdef QT_DEMO_HAVE_WIDGETS
    auto *w = new DemoWidget(g_scene);
    w->setWindowTitle(QStringLiteral("Qt 6.8.3 OHOS Demo"));
    w->setGeometry(QRect(QPoint(0, 0), initialSize));
    w->show();
    g_widget = w;
#else
    auto *w = new DemoWindow(g_scene);
    w->setTitle(QStringLiteral("Qt 6.8.3 OHOS Demo"));
    w->setGeometry(QRect(QPoint(0, 0), initialSize));
    w->show();
    g_window = w;
#endif

    g_started = true;
    MaybeAttachXComponent();

    std::string backend = "qwindow";
#ifdef QT_DEMO_HAVE_WIDGETS
    backend = "widgets";
#endif
    std::string js = "{";
    js += "\"ok\":true";
    js += ",\"qtVersion\":\"" + std::string(qVersion()) + "\"";
    js += ",\"platform\":\"" + JsonEscape(platformName.toStdString()) + "\"";
    js += ",\"backend\":\"" + backend + "\"";
    js += ",\"attached\":" + std::string(g_attached ? "true" : "false");
    js += ",\"nativeDir\":\"" + JsonEscape(g_nativeDir) + "\"";
    js += ",\"pluginsDir\":\"" + JsonEscape(g_pluginsPlatforms) + "\"";
    js += ",\"fontFamily\":\"" + JsonEscape(g_scene->fontFamily.toStdString()) + "\"";
    js += ",\"fontCount\":" + std::to_string(families.size());
    js += ",\"screen\":\"" + std::to_string(initialSize.width()) + "x"
          + std::to_string(initialSize.height()) + "\"";
    js += "}";
    g_status = js;
    LogInfo("Qt started: " + g_status);
    return g_status;
}

void StopQt()
{
#ifdef QT_DEMO_HAVE_WIDGETS
    if (g_widget)
        g_widget->hide();
#else
    if (g_window)
        g_window->hide();
#endif
    if (g_app)
        g_app->processEvents(QEventLoop::AllEvents, 0);
    g_started = false;
    LogInfo("Qt demo stopped");
}

} // namespace

// ---------------------------------------------------------------------------------------------
// NAPI entry points
// ---------------------------------------------------------------------------------------------
namespace {

napi_value JsStart(napi_env env, napi_callback_info info)
{
    size_t argc = 1;
    napi_value args[1] = { nullptr };
    napi_get_cb_info(env, info, &argc, args, nullptr, nullptr);
    std::string filesDir;
    if (argc > 0 && args[0] != nullptr) {
        napi_valuetype t = napi_undefined;
        napi_typeof(env, args[0], &t);
        if (t == napi_string)
            filesDir = ReadNapiString(env, args[0]);
    }
    std::string res;
    try {
        res = StartQt(filesDir);
    } catch (const std::exception &e) {
        res = Fail(std::string("exception: ") + e.what());
    } catch (...) {
        res = Fail("unknown exception while starting Qt");
    }
    return MakeNapiString(env, res);
}

napi_value JsPump(napi_env env, napi_callback_info info)
{
    (void)info;
    if (g_app) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 0);
        if (g_xcomponent && !g_attached && g_started)
            MaybeAttachXComponent();
    }
    return MakeNapiString(env, g_status);
}

napi_value JsStop(napi_env env, napi_callback_info info)
{
    (void)info;
    StopQt();
    return MakeNapiString(env, "stopped");
}

napi_value JsStatus(napi_env env, napi_callback_info info)
{
    (void)info;
    return MakeNapiString(env, g_status);
}

bool ReadDoubleArg(napi_env env, napi_callback_info info, double *out)
{
    size_t argc = 1;
    napi_value args[1] = { nullptr };
    napi_get_cb_info(env, info, &argc, args, nullptr, nullptr);
    if (argc < 1 || args[0] == nullptr)
        return false;
    napi_valuetype t = napi_undefined;
    napi_typeof(env, args[0], &t);
    if (t != napi_number)
        return false;
    return napi_get_value_double(env, args[0], out) == napi_ok;
}

// ArkUI overlay control bar -> Qt scene (state changes are rendered by QPainter on the next pump).
napi_value JsSetHue(napi_env env, napi_callback_info info)
{
    double v = 0.0;
    if (g_scene && ReadDoubleArg(env, info, &v))
        g_scene->setHue(v);
    return MakeNapiString(env, g_status);
}

napi_value JsSetSpeed(napi_env env, napi_callback_info info)
{
    double v = 1.0;
    if (g_scene && ReadDoubleArg(env, info, &v))
        g_scene->setSpeed(v);
    return MakeNapiString(env, g_status);
}

napi_value JsSetPaused(napi_env env, napi_callback_info info)
{
    size_t argc = 1;
    napi_value args[1] = { nullptr };
    napi_get_cb_info(env, info, &argc, args, nullptr, nullptr);
    bool paused = false;
    if (argc >= 1 && args[0] != nullptr) {
        napi_valuetype t = napi_undefined;
        napi_typeof(env, args[0], &t);
        if (t == napi_boolean)
            napi_get_value_bool(env, args[0], &paused);
    }
    if (g_scene)
        g_scene->setPaused(paused);
    return MakeNapiString(env, g_status);
}

napi_value JsTogglePause(napi_env env, napi_callback_info info)
{
    (void)info;
    if (g_scene)
        g_scene->togglePause();
    return MakeNapiString(env, g_status);
}

napi_value JsAddBall(napi_env env, napi_callback_info info)
{
    (void)info;
    if (g_scene)
        g_scene->addBall();
    return MakeNapiString(env, g_status);
}

napi_value JsReset(napi_env env, napi_callback_info info)
{
    (void)info;
    if (g_scene)
        g_scene->reset();
    return MakeNapiString(env, g_status);
}

} // namespace

EXTERN_C_START
static napi_value Init(napi_env env, napi_value exports)
{
    napi_property_descriptor desc[] = {
        { "start", nullptr, JsStart, nullptr, nullptr, nullptr, napi_default, nullptr },
        { "pump", nullptr, JsPump, nullptr, nullptr, nullptr, napi_default, nullptr },
        { "stop", nullptr, JsStop, nullptr, nullptr, nullptr, napi_default, nullptr },
        { "status", nullptr, JsStatus, nullptr, nullptr, nullptr, napi_default, nullptr },
        { "setHue", nullptr, JsSetHue, nullptr, nullptr, nullptr, napi_default, nullptr },
        { "setSpeed", nullptr, JsSetSpeed, nullptr, nullptr, nullptr, napi_default, nullptr },
        { "setPaused", nullptr, JsSetPaused, nullptr, nullptr, nullptr, napi_default, nullptr },
        { "togglePause", nullptr, JsTogglePause, nullptr, nullptr, nullptr, napi_default, nullptr },
        { "addBall", nullptr, JsAddBall, nullptr, nullptr, nullptr, napi_default, nullptr },
        { "reset", nullptr, JsReset, nullptr, nullptr, nullptr, napi_default, nullptr },
    };
    napi_define_properties(env, exports, sizeof(desc) / sizeof(desc[0]), desc);

    // When ArkUI loads this module for XComponent({ libraryname: 'qtdemo' }), the exports
    // object carries the native XComponent handle (same pattern as SDL3's OHOS port).
    napi_value xcompObj = nullptr;
    if (napi_get_named_property(env, exports, OH_NATIVE_XCOMPONENT_OBJ, &xcompObj) == napi_ok
            && xcompObj != nullptr) {
        napi_valuetype t = napi_undefined;
        napi_typeof(env, xcompObj, &t);
        if (t == napi_object) {
            OH_NativeXComponent *comp = nullptr;
            if (napi_unwrap(env, xcompObj, reinterpret_cast<void **>(&comp)) == napi_ok
                    && comp != nullptr) {
                g_xcomponent = comp;
                LogInfo("native XComponent handle received from NAPI exports");
                MaybeAttachXComponent();
            }
        }
    }
    return exports;
}
EXTERN_C_END

static napi_module qtdemoModule = {
    .nm_version = 1,
    .nm_flags = 0,
    .nm_filename = nullptr,
    .nm_register_func = Init,
    .nm_modname = "qtdemo",
    .nm_priv = ((void *)0),
    .reserved = { 0 },
};

extern "C" __attribute__((constructor)) void RegisterQtDemoModule(void)
{
    napi_module_register(&qtdemoModule);
}
