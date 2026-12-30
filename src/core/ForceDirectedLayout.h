#pragma once

#include <p3/Sprint3.h>

namespace p3 {

// Coordinates are scene centers, keyed by the original (case-sensitive) note IDs.
class ForceDirectedLayout final : public GraphLayout {
public:
    [[nodiscard]] NodePositions layout(const LinkGraph& graph) const override;
};

} // namespace p3
