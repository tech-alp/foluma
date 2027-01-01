#pragma once

#include "scene_plan.hpp"

#include <QObject>
#include <QProcess>
#include <QTemporaryDir>
#include <QVariantList>
#include <QtQmlIntegration/qqmlintegration.h>

namespace foluma::storyboard
{
class StoryboardModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY changed)
    Q_PROPERTY(QString documentPath READ documentPath WRITE setDocumentPath NOTIFY changed)
    Q_PROPERTY(QUrl projectFolder READ projectFolder NOTIFY changed)
    Q_PROPERTY(int fps READ fps NOTIFY changed)
    Q_PROPERTY(int frames READ frames NOTIFY changed)
    Q_PROPERTY(QVariantList nodes READ nodes NOTIFY changed)
    Q_PROPERTY(QVariantList edges READ edges NOTIFY changed)
    Q_PROPERTY(QVariantList timeline READ timeline NOTIFY changed)
    Q_PROPERTY(QVariantList placements READ placements NOTIFY changed)
    Q_PROPERTY(QVariantList sceneCatalog READ sceneCatalog NOTIFY changed)
    Q_PROPERTY(bool timelineEditable READ timelineEditable NOTIFY changed)
    Q_PROPERTY(int generation READ generation NOTIFY changed)
    Q_PROPERTY(QString problem READ problem NOTIFY changed)
    Q_PROPERTY(QString notice READ notice NOTIFY renderChanged)
    Q_PROPERTY(QUrl preview READ preview NOTIFY renderChanged)
    Q_PROPERTY(QUrl poster READ poster NOTIFY changed)
    Q_PROPERTY(bool previewCurrent READ previewCurrent NOTIFY renderChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY renderChanged)
    Q_PROPERTY(bool canRender READ canRender NOTIFY changed)

public:
    explicit StoryboardModel(QObject *parent = nullptr);
    ~StoryboardModel() override;

    const QString &text() const { return text_; }
    void setText(const QString &);
    const QString &documentPath() const { return documentPath_; }
    void setDocumentPath(const QString &);
    QUrl projectFolder() const;

    int fps() const { return storyboard_ ? storyboard_->fps : 0; }
    int frames() const { return plan_ ? plan_->frames : 0; }
    QVariantList nodes() const;
    QVariantList edges() const;
    QVariantList timeline() const;
    QVariantList placements() const;
    QVariantList sceneCatalog() const;
    bool timelineEditable() const;
    int generation() const { return generation_; }
    QString problem() const { return problem_; }
    QString notice() const { return notice_; }
    QUrl preview() const { return preview_; }
    QUrl poster() const;
    bool previewCurrent() const { return !preview_.isEmpty() && previewSpec_ == manifest(); }
    bool busy() const { return !pendingOutput_.isEmpty(); }
    bool canRender() const { return plan_.has_value() && !program_.isEmpty(); }

    Q_INVOKABLE bool connectPorts(const QString &from, const QString &output, const QString &to, const QString &input);
    Q_INVOKABLE QVariantList inputChoices(const QString &node, const QString &port) const;
    Q_INVOKABLE bool setInput(const QString &node, const QString &port, const QString &source);
    Q_INVOKABLE bool replaceSource(const QString &id, const QUrl &source);
    Q_INVOKABLE bool disconnectInput(const QString &node, const QString &port);
    Q_INVOKABLE bool moveNode(const QString &id, int x, int y);
    Q_INVOKABLE bool setFrames(const QString &id, int frames);
    Q_INVOKABLE bool setTransition(const QString &id, const QString &style, const QString &easing);
    Q_INVOKABLE bool addNode(const QString &kind, const QUrl &source = {});
    Q_INVOKABLE bool removeNode(const QString &id);
    Q_INVOKABLE bool movePlacements(const QList<int> &indices, int boundary, int expectedGeneration);
    Q_INVOKABLE bool insertScene(const QString &id, int boundary, int expectedGeneration);
    Q_INVOKABLE void renderPreview();
    Q_INVOKABLE void renderFile(const QUrl &);
    Q_INVOKABLE void cancelRender();

signals:
    void changed();
    void renderChanged();
    void editRequested(const QString &text);
    void nodeAdded(const QString &id);

private:
    void refresh();
    bool publish(const Storyboard &);
    bool refuse(const QString &);
    bool publishTimeline(const Storyboard &);
    QJsonObject manifest() const;
    void render(const QString &output, bool preview);
    void finishRender(bool success, const QString &error);

    QString text_;
    QString documentPath_;
    QString problem_;
    QString notice_;
    QString program_;
    std::optional<Storyboard> storyboard_ = std::nullopt;
    int generation_ = 0;
    std::optional<TimelineOrder> order_ = std::nullopt;
    std::optional<ScenePlan> plan_ = std::nullopt;
    QUrl preview_;
    QJsonObject previewSpec_;

    QTemporaryDir scratch_;
    std::optional<QTemporaryDir> outputStage_ = std::nullopt;
    QProcess process_;
    QString pendingOutput_;
    QJsonObject pendingSpec_;
    QByteArray stderr_;
    bool pendingPreview_ = false;
    bool cancelled_ = false;
};
} // namespace foluma::storyboard
