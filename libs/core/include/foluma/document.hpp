#pragma once

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

namespace foluma
{
struct Model
{
    virtual ~Model() = default;
};
struct State
{
    std::string source, documentId, blockId, type;
    std::shared_ptr<const Model> model;
};
struct Edit
{
    std::string documentId, taskId, operation;
    std::variant<std::string, bool> value;
};
class Codec
{
public:
    virtual ~Codec() = default;
    virtual State parse(std::string source) const = 0;
    virtual State apply(const State &, const std::vector<Edit> &) const = 0;
};
struct Result
{
    bool changed = false;
    std::string error;
    explicit operator bool() const { return error.empty(); }
};
} // namespace foluma
