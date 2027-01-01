#pragma once

#include <QList>
#include <QString>
#include <optional>

namespace foluma::files
{
enum class ExportFormat
{
    Pdf,
    Html,
    OpenDocument,
    Markdown,
};
enum class ExportPageSize
{
    A4,
    Letter,
};
struct ExportOptions
{
    ExportPageSize pageSize = ExportPageSize::A4;
    int marginMillimeters = 16;
};
struct ExportDescriptor
{
    ExportFormat format;
    QString id, title, suffix, description;
    bool pageOptions = false;
    bool visualInDesktop = false;
};
struct ExportResult
{
    QString error;
    qint64 bytes = 0;
    explicit operator bool() const { return error.isEmpty(); }
};

// The registry exposes only formats supported by this Qt build.
QList<ExportDescriptor> exportFormats();
std::optional<ExportFormat> exportFormat(const QString &id);

// Writes one committed Markdown snapshot. No assets, sidecars or external resources are read.
// PDF/ODT require QGuiApplication. The destination must be a new file with the descriptor's suffix.
ExportResult exportDocument(const QString &markdown, ExportFormat format, const QString &destination,
                            const ExportOptions &options = {});
} // namespace foluma::files
