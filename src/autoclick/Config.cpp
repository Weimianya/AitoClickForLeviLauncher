#include "autoclick/Config.hpp"

namespace autoclick {

nlohmann::json makeDefaultConfigJson() {
    return pl::reflection::serialize(ModConfig{});
}

nlohmann::json makeConfigSchemaJson() {
    return pl::config::schema(ModConfig{});
}

} // namespace autoclick
