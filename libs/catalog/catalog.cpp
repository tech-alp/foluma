#include <foluma/catalog.hpp>
#include <foluma/flow.hpp>
#include <foluma/plan.hpp>
#include <foluma/question.hpp>

namespace foluma
{
const Registry &defaultCatalog()
{
    static const auto catalog = [] {
        auto registry = builtInPlugins();
        registry.add(std::make_shared<FlowPlugin>());
        registry.add(questionBlock());
        return registry;
    }();
    return catalog;
}
} // namespace foluma
