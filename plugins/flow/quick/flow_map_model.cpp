#include "flow_map_model.hpp"
#include <algorithm>
#include <foluma/flow.hpp>

namespace foluma::quick
{
namespace
{
QVariantMap sample(const MarkdownCode &code, const std::string &from = {})
{
    // The fence must be longer than any run of backticks in the sample.
    std::size_t longest = 2, run = 0;
    for (const char c : code.text) {
        run = c == '`' ? run + 1 : 0;
        longest = std::max(longest, run);
    }
    const std::string fence(longest + 1, '`');
    return {{"from", QString::fromStdString(from)},
            {"language", QString::fromStdString(code.language)},
            {"code", QString::fromStdString(fence + code.language + "\n" + code.text + fence)}};
}
} // namespace
void FlowMapModel::setSession(DocumentSession *session)
{
    if (session == session_) {
        return;
    }
    if (session_) {
        disconnect(session_, nullptr, this, nullptr);
    }
    session_ = session;
    if (session_) {
        connect(session_, &DocumentSession::changed, this, &FlowMapModel::update);
    }
    emit sessionChanged();
    update();
}
void FlowMapModel::setColumns(int columns)
{
    if (columns == columns_) {
        return;
    }
    columns_ = columns;
    emit columnsChanged();
    update();
}
bool FlowMapModel::place(const QString &id, int x, int y)
{
    if (!session_) {
        return false;
    }
    const auto revision = session_->revision();
    const auto &state = session_->session()->state();
    const auto edit = [&](const QString &step, int left, int top) {
        const auto text =
            QStringLiteral("%1 %2").arg(std::clamp(left, -99999, 99999)).arg(std::clamp(top, -99999, 99999));
        return Edit{state.documentId, step.toStdString(), "placeStep", text.toStdString()};
    };
    std::vector<Edit> edits;
    // A placed step gives the map rows of three. A narrower map keeps the shape on the screen
    // only when every step gets its position.
    if (!placed_ && columns_ < 3) {
        for (const auto &item : std::as_const(steps_)) {
            const auto step = item.toMap();
            edits.push_back(edit(step["id"].toString(), step["x"].toInt(), step["y"].toInt()));
        }
    }
    edits.push_back(edit(id, x, y));
    return session_->submit(edits, revision);
}
bool FlowMapModel::tidy()
{
    return session_ && session_->submit({{session_->session()->state().documentId, "", "tidySteps", std::string()}},
                                        session_->revision());
}
void FlowMapModel::update()
{
    QVariantList next;
    bool placed = false;
    if (session_ && session_->editable() && session_->session()->state().type == "foluma.flow") {
        const auto &model = flow(session_->session()->state());
        const auto places = layoutFlow(model, columns_);
        const auto indexOf = [&](const std::string &id) {
            return static_cast<int>(std::ranges::find(model.steps, id, &FlowStep::id) - model.steps.begin());
        };
        for (std::size_t i = 0; i < model.steps.size(); ++i) {
            const auto &step = model.steps[i];
            placed = placed || step.position;
            QVariantList links, inputs;
            for (const auto &link : step.next) {
                links.push_back(QVariantMap{{"to", indexOf(link.to)}, {"label", QString::fromStdString(link.label)}});
            }
            if (step.in) {
                inputs.push_back(sample(*step.in));
            }
            else {
                // A step takes what earlier steps give it; a link back does not feed the first pass.
                for (std::size_t from = 0; from < i; ++from) {
                    const auto &source = model.steps[from];
                    if (source.out && std::ranges::contains(source.next, step.id, &FlowLink::to)) {
                        inputs.push_back(sample(*source.out, source.title));
                    }
                }
            }
            next.push_back(QVariantMap{{"id", QString::fromStdString(step.id)},
                                       {"title", QString::fromStdString(step.title)},
                                       {"by", QString::fromStdString(step.by)},
                                       {"gives", QString::fromStdString(step.gives)},
                                       {"text", QString::fromStdString(step.text)},
                                       {"x", places[i].x},
                                       {"y", places[i].y},
                                       {"links", links},
                                       {"inputs", inputs},
                                       {"output", step.out ? QVariantList{sample(*step.out)} : QVariantList{}}});
        }
    }
    // Most edits leave the flow as it is; the view then keeps its items and its playback.
    if (next != steps_ || placed != placed_) {
        placed_ = placed;
        steps_ = std::move(next);
        emit stepsChanged();
    }
}
} // namespace foluma::quick
