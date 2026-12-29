#pragma once
#include <string>

namespace autodeco {

/// Renders the sprites of object ids [from, to] into PNG contact sheets (96 per sheet, id written under each).
/// Files go to <geode dir>/autodeco/. Returns a short status text for the popup.
std::string renderCatalog(int from, int to);

} // namespace autodeco
