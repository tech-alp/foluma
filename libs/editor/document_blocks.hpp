#pragma once

#include <QAbstractListModel>
#include <QJsonValue>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include <foluma/document.hpp>

namespace foluma::quick
{
class DocumentSession;

// Top-level Markdown blocks of the open document, keyed by session-scoped ids.
// Rows update in place by id, so a view keeps its delegates (and their focus) across edits.
class DocumentBlocks final : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("DocumentSession owns the document blocks")
    Q_PROPERTY(bool editable READ editable NOTIFY editableChanged)
public:
    enum Role
    {
        Id = Qt::UserRole + 1,
        Type,
        Level,
        Text,
        Content,
        TaskId,
        Checked,
        ImageWidth,
        ImageAlign,
        ImageCaption,
        ExtensionType,
        ExtensionText,
        BlockProperties,
    };
    explicit DocumentBlocks(DocumentSession &owner);
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &, int) const override;
    QHash<int, QByteArray> roleNames() const override;
    bool editable() const;
    void sync();

    Q_INVOKABLE int indexOf(const QString &id) const;
    Q_INVOKABLE QString idAt(int row) const;
    Q_INVOKABLE QVariantMap block(const QString &id) const;
    Q_INVOKABLE QVariantMap blockAt(int row) const;
    // Place of a marked section among the sections of the document, from 1; 0 when there is none.
    Q_INVOKABLE int sectionNumber(const QString &taskId) const;
    // Content is the text shown in the editor: a heading without its # prefix, a checklist item without its marker.
    Q_INVOKABLE bool setContent(const QString &id, const QString &content, qulonglong expected);
    // Edit only the content between a registered block's fences.
    Q_INVOKABLE bool setExtensionText(const QString &id, const QString &text, qulonglong expected);
    // Native property edits retain all other properties and share the document revision and undo.
    Q_INVOKABLE bool setBlockProperty(const QString &id, const QString &key, const QJsonValue &value,
                                      qulonglong expected);
    // The same for several blocks, block id to content, as one undo step.
    Q_INVOKABLE bool setContents(const QVariantMap &contents, qulonglong expected);
    // Returns the new block's id, or an empty string on failure. An empty id appends. Empty Markdown adds
    // an empty paragraph below an existing block.
    Q_INVOKABLE QString insertAfter(const QString &id, const QString &markdown, qulonglong expected);
    Q_INVOKABLE bool setChecked(const QString &id, bool checked, qulonglong expected);
    // Writes the image's <!-- foluma-image: ... --> marker; width 0 and "left" drop it.
    Q_INVOKABLE bool setImageLayout(const QString &id, int width, const QString &align, qulonglong expected);
    // Writes the caption as the title of the image, ![alt](target "caption"); an empty one drops the title.
    Q_INVOKABLE bool setImageCaption(const QString &id, const QString &caption, qulonglong expected);
    Q_INVOKABLE bool move(const QString &id, const QString &target, qulonglong expected);
    // Removes all blocks in one step, so one undo restores them.
    Q_INVOKABLE bool remove(const QStringList &ids, qulonglong expected);
    // Deletes across blocks in one step: `first` gets the raw Markdown left over (or goes when it is
    // blank), and `removed` blocks go.
    Q_INVOKABLE bool replaceRange(const QString &first, const QString &markdown, const QStringList &removed,
                                  qulonglong expected);
signals:
    void editableChanged();

private:
    struct Row
    {
        Block block;
        QString text, extensionText, extensionType;
        QVariantMap properties;
    };
    static QString content(const Row &);
    static QString markdown(const Row &, const QString &content);
    std::vector<Row> current() const;
    bool submit(const char *operation, const QString &id, const QString &value, qulonglong expected);
    DocumentSession &owner_;
    std::vector<Row> rows_;
    bool editable_ = false;
};
} // namespace foluma::quick
