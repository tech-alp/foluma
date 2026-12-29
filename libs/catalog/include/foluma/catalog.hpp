#pragma once

#include <foluma/markdown.hpp>

namespace foluma
{
// The default distribution's parser/editor/authoring contract. Hosts can still build custom registries.
const Registry &defaultCatalog();
} // namespace foluma
