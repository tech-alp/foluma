#pragma once

#include "spelling.hpp"

#include <QAbstractListModel>
#include <QtQml/qqmlregistration.h>

namespace foluma::spelling
{
class MarkdownSpellcheck : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QStringList dictionaries READ dictionaryCodes CONSTANT)
    Q_PROPERTY(QString error READ error NOTIFY resultChanged)
    Q_PROPERTY(bool truncated READ truncated NOTIFY resultChanged)

public:
    enum Roles
    {
        WordRole = Qt::UserRole + 1,
        SuggestionsRole,
    };

    explicit MarkdownSpellcheck(QObject *parent = nullptr) : QAbstractListModel(parent) {}

    QStringList dictionaryCodes() const { return dictionaries(); }
    QString error() const { return report_.error; }
    bool truncated() const { return report_.truncated; }

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    Q_INVOKABLE void check(const QString &markdown, const QString &dictionary);

signals:
    void resultChanged();

private:
    Report report_;
};
} // namespace foluma::spelling
