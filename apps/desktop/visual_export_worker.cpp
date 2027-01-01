#include "visual_export_worker.hpp"
#include "project_paths.hpp"
#include "viewer_controller.hpp"
#include "viewer_engine.hpp"

#include <QBuffer>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QJSValue>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPageLayout>
#include <QPainter>
#include <QPdfWriter>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QTimer>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

namespace foluma::desktop
{
namespace
{
int reply(const QJsonObject &value, int code)
{
    const auto bytes = QJsonDocument(value).toJson(QJsonDocument::Compact) + '\n';
    std::fwrite(bytes.constData(), 1, size_t(bytes.size()), stdout);
    return code;
}
int fail(const QString &error)
{
    return reply({{"ok", false}, {"error", error}}, 1);
}
void settle(int milliseconds = 40)
{
    QEventLoop loop;
    QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
    loop.exec();
}
QVariantList measuredRows(QQuickItem &view)
{
    QVariant result;
    if (!QMetaObject::invokeMethod(&view, "visualRows", Q_RETURN_ARG(QVariant, result))) {
        return {};
    }
    if (result.metaType() == QMetaType::fromType<QJSValue>()) {
        return result.value<QJSValue>().toVariant().toList();
    }
    return result.toList();
}
QVariantList stableRows(QQuickWindow &window, QQuickItem &view, int count)
{
    QElapsedTimer timer;
    timer.start();
    QVariantList previous;
    int stable = 0;
    while (timer.elapsed() < 15000) {
        window.update();
        settle(60);
        const auto rows = measuredRows(view);
        if (rows.size() == count && rows == previous) {
            if (++stable >= 3) {
                return rows;
            }
        }
        else {
            stable = 0;
        }
        previous = rows;
    }
    return {};
}

bool writeAll(QIODevice &output, const QByteArray &data)
{
    return output.write(data) == data.size();
}

int capture(const QJsonObject &request)
{
    const auto appearance = request.value("appearance").toObject().toVariantMap();
    const int width = appearance.value("width").toInt();
    const auto seed = QColor(appearance.value("seed").toString());
    const auto language = appearance.value("language").toString();
    const auto face = appearance.value("textFace").toString();
    const int offset = appearance.value("textOffset").toInt();
    const int textWidth = appearance.value("textWidth").toInt();
    if (width < 320 || width > 1800 || !seed.isValid() || offset < -8 || offset > 20 || textWidth < 0 ||
        textWidth > 1800 || (language != "tr" && language != "en") ||
        (face != "sans" && face != "serif" && face != "mono")) {
        return fail(
            QStringLiteral("Visual export requires an editor width of 320–1800 pixels and valid appearance settings."));
    }
    const auto format = request.value("format").toString();
    const auto paper = request.value("pageSize").toString();
    const auto margin = request.value("marginMillimeters").toInt();
    const auto target = project::newDestination(request.value("destination").toString());
    if ((format != "pdf" && format != "html") || (paper != "a4" && paper != "letter") ||
        (margin != 8 && margin != 16 && margin != 24) || target.isEmpty() ||
        QFileInfo(target).suffix().compare(format, Qt::CaseInsensitive) != 0) {
        return fail(QStringLiteral("Choose a new PDF or HTML file and valid paper settings."));
    }
    const QPageLayout layout(QPageSize(paper == "letter" ? QPageSize::Letter : QPageSize::A4), QPageLayout::Portrait,
                             QMarginsF(margin, margin, margin, margin), QPageLayout::Millimeter);
    const QRectF printArea = layout.paintRect(QPageLayout::Point);
    if (printArea.isEmpty()) {
        return fail(QStringLiteral("The selected paper has no printable area."));
    }

    ViewerController controller;
    if (!controller.openVisualSnapshot(request.value("source").toString(), request.value("documentPath").toString())) {
        return fail(
            QStringLiteral("Visual export supports a valid Markdown snapshot of 1–300 blocks and up to 2 MiB."));
    }
    QQmlApplicationEngine engine;
    if (!configureViewerEngine(engine)) {
        return fail(QStringLiteral("Could not initialize the isolated editor."));
    }
    engine.setInitialProperties({{"controller", QVariant::fromValue(&controller)},
                                 {"visualExport", true},
                                 {"visualAppearance", appearance},
                                 {"width", width},
                                 {"height", 900}});
    engine.loadFromModule("Foluma.Desktop", "DesktopMain");
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
    if (!window) {
        return fail(QStringLiteral("Could not load the native editor."));
    }
    auto *view = window->findChild<QQuickItem *>("documentScroll");
    if (!view) {
        return fail(QStringLiteral("Could not find the native document view."));
    }
    settle(150);

    // Crop only the outer empty document margins, retaining the actual text column, gutter and task markers.
    const auto left = (std::max) (0, int(std::floor(view->property("contentInset").toReal() - 8)));
    const auto right = (std::min) (int(std::floor(view->width())),
                                   int(std::ceil(view->width() - view->property("trailingInset").toReal() + 8)));
    const auto captureWidth = right - left;
    if (captureWidth < 200) {
        return fail(QStringLiteral("The native document column is too narrow."));
    }
    const auto pageHeight = int(std::floor(captureWidth * printArea.height() / printArea.width()));
    window->resize(width, pageHeight);
    const auto count = controller.model()->blocks()->rowCount();
    const auto rows = stableRows(*window, *view, count);
    if (rows.size() != count) {
        return fail(QStringLiteral("The document could not finish laying out its native blocks."));
    }
    const auto viewport = (std::min) (pageHeight, int(std::floor(view->height())));
    if (viewport < 100) {
        return fail(QStringLiteral("The native document viewport is too small."));
    }
    int start = int(std::floor(rows.first().toMap().value("top").toReal() - view->property("topMargin").toReal()));
    const int last =
        int(std::ceil(rows.last().toMap().value("bottom").toReal() + view->property("bottomMargin").toReal()));
    if (last <= start || last - start > 100000) {
        return fail(QStringLiteral("The document is too long for one visual export."));
    }
    const auto lastBottom = rows.last().toMap().value("bottom").toReal();

    QTemporaryFile output(QFileInfo(target).dir().filePath(".foluma-visual-XXXXXX"));
    if (!output.open()) {
        return fail(output.errorString());
    }
    std::unique_ptr<QPdfWriter> pdf;
    QPainter painter;
    const auto *theme = window->property("theme").value<QObject *>();
    const auto background = theme ? theme->property("surface").value<QColor>() : QColor{};
    if (!background.isValid()) {
        return fail(QStringLiteral("Could not read the native document surface color."));
    }
    if (format == "pdf") {
        pdf = std::make_unique<QPdfWriter>(&output);
        pdf->setTitle(QFileInfo(target).completeBaseName());
        pdf->setResolution(192);
        if (!pdf->setPageLayout(layout) || !painter.begin(pdf.get())) {
            return fail(QStringLiteral("Could not start the visual PDF."));
        }
    }
    else {
        const auto title = QFileInfo(target).completeBaseName().toHtmlEscaped();
        const auto header =
            QStringLiteral("<!doctype html><html><head><meta charset=\"utf-8\">"
                           "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
                           "<meta http-equiv=\"Content-Security-Policy\" content=\"default-src 'none'; "
                           "img-src data:; style-src 'unsafe-inline'; base-uri 'none'; form-action 'none'\">"
                           "<title>%1</title><style>body{margin:0;background:%2}main{max-width:%3px;margin:auto}"
                           "img{display:block;width:100%;height:auto}</style></head>"
                           "<body><main aria-label=\"Visual document export (raster images; text is not selectable)\">")
                .arg(title, background.name())
                .arg(captureWidth);
        if (!writeAll(output, header.toUtf8())) {
            return fail(QStringLiteral("Could not start the visual HTML."));
        }
    }

    int pages = 0;
    while (start < last) {
        if (++pages > 100) {
            return fail(QStringLiteral("Visual export exceeds 100 pages."));
        }
        int end = (std::min) (last, start + viewport);
        // Keep any block that fits on one page whole; split an oversized block into continuous raster slices.
        for (const auto &entry : rows) {
            const auto row = entry.toMap();
            const auto top = row.value("top").toReal();
            const auto bottom = row.value("bottom").toReal();
            if (top < end && bottom > end && bottom - top <= viewport && std::floor(top) > start) {
                end = int(std::floor(top));
                break;
            }
        }
        if (end <= start) {
            return fail(QStringLiteral("The visual page boundary could not be determined."));
        }
        const qreal maxY = (std::max) (view->property("originY").toReal() - view->property("topMargin").toReal(),
                                       view->property("originY").toReal() + view->property("contentHeight").toReal() +
                                           view->property("bottomMargin").toReal() - view->height());
        view->setProperty("contentY", (std::min) (qreal(start), maxY));
        window->update();
        settle(70);
        const auto current = measuredRows(*view);
        if (current.size() != count || std::abs(current.last().toMap().value("bottom").toReal() - lastBottom) > 0.5) {
            return fail(QStringLiteral("Native block geometry changed during visual export."));
        }
        const auto frame = window->grabWindow();
        if (frame.isNull()) {
            return fail(QStringLiteral("Could not capture the isolated editor."));
        }
        const auto scale = qreal(frame.width()) / window->width();
        const auto scene = view->mapToScene(QPointF(0, 0));
        const auto currentY = view->property("contentY").toReal();
        const auto x = qRound((scene.x() + left) * scale);
        const auto y = qRound((scene.y() + start - currentY) * scale);
        const QRect area(x, y, qRound(captureWidth * scale), qRound((end - start) * scale));
        if (!frame.rect().contains(area)) {
            return fail(QStringLiteral("The isolated editor did not expose a complete page."));
        }
        const QImage image = frame.copy(area);
        if (pdf) {
            if (pages > 1 && !pdf->newPage()) {
                return fail(QStringLiteral("Could not start another visual PDF page."));
            }
            const auto surface = QRectF(0, 0, pdf->width(), pdf->height());
            painter.fillRect(surface, background);
            painter.drawImage(QRectF(0, 0, surface.width(), surface.width() * image.height() / image.width()), image);
        }
        else {
            QByteArray png;
            QBuffer buffer(&png);
            if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG") ||
                !writeAll(output, "<img alt=\"Rendered page " + QByteArray::number(pages) +
                                      "\" src=\"data:image/png;base64," + png.toBase64() + "\">\n")) {
                return fail(QStringLiteral("Could not write a visual HTML page."));
            }
        }
        if (output.size() > 128LL * 1024 * 1024) {
            return fail(QStringLiteral("Visual export exceeds 128 MiB."));
        }
        start = end;
    }
    if (pdf) {
        painter.end();
        pdf.reset();
    }
    else if (!writeAll(output, "</main></body></html>\n")) {
        return fail(QStringLiteral("Could not finish the visual HTML."));
    }
    if (!output.flush() || output.error() != QFileDevice::NoError || output.size() < 100 ||
        output.size() > 128LL * 1024 * 1024) {
        return fail(QStringLiteral("Could not finish the visual export."));
    }
    if (format == "pdf" && (!output.seek(0) || output.read(5) != "%PDF-" || !output.seek(output.size() - 6) ||
                            !output.read(6).trimmed().endsWith("%%EOF"))) {
        return fail(QStringLiteral("The visual PDF is incomplete."));
    }
    if (!output.rename(target)) {
        return fail(QStringLiteral("Could not publish visual export without replacing an existing file."));
    }
    output.setAutoRemove(false);
    return reply({{"ok", true}, {"pages", pages}, {"blocks", count}, {"captureWidth", captureWidth}}, 0);
}
} // namespace

int runVisualExportWorker(int argc, char **argv)
{
    const auto path = QString::fromLocal8Bit(argv[2]);
    // This subprocess is always isolated from the user's visible compositor and settings.
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("QT_QUICK_BACKEND", "software");
    qputenv("QT_SCALE_FACTOR", "2");
    qputenv("QML_DISABLE_DISK_CACHE", "1");
    QGuiApplication app(argc, argv);
    // Keep even the worker's isolated settings inside the parent-owned stage.
    const QTemporaryDir settings(QFileInfo(path).dir().filePath("settings-XXXXXX"));
    if (!settings.isValid()) {
        return fail(QStringLiteral("Could not allocate isolated visual settings."));
    }
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName("FolumaVisualExport");
    QCoreApplication::setApplicationName("FolumaVisualExport");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
    QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, settings.path());
    QFile input(path);
    if (!input.open(QIODevice::ReadOnly)) {
        return fail(QStringLiteral("Could not read the private visual snapshot."));
    }
    const auto data = input.read(8 * 1024 * 1024 + 1);
    const auto request = QJsonDocument::fromJson(data);
    if (data.size() > 8 * 1024 * 1024 || !request.isObject()) {
        return fail(QStringLiteral("Invalid visual export snapshot."));
    }
    return capture(request.object());
}
} // namespace foluma::desktop
