#pragma once
#include <Geode/Geode.hpp>
#include "Generator.hpp"
#include "Types.hpp"
#include <vector>

namespace autodeco {

struct Collected {
    std::vector<RawObject> raw;
    std::vector<GameObject*> handles; // same indexing as raw
    LevelInfo info;                   // speed portals, start speed, guidelines, song offset
};

/// Reads hitbox objects (blocks, slopes, spikes/saws) plus level timing info from the live editor.
Collected collectFromEditor(LevelEditorLayer* editor, int decoEditorLayer);

/// Creates the generated objects in the editor and hides the originals if requested.
/// NOTE: deliberately no native undo entry (those functions do not exist in the Android build).
/// Returns the number of created objects.
int applyToEditor(LevelEditorLayer* editor, Collected const& src, GenResult const& gen);

/// "Undo": deletes everything on the mod's editor layer and makes the hidden originals visible again.
/// Returns the number of removed deco objects.
int undoDeco(LevelEditorLayer* editor, int decoEditorLayer);

/// Optional glow decoration ids found by scanning object frame names for "glow" (experimental, may be empty).
std::vector<int> discoverGlowObjects();

GenOptions optionsFromSettings();

/// Stores the currently selected editor objects as a deco template for blocks (hazard=false) or spikes.
/// Returns the number of pieces, -1 nothing selected, -2 no block/spike inside the selection.
int captureTemplate(LevelEditorLayer* editor, bool hazard);
void clearTemplates();
int templateCount(bool hazard);

} // namespace autodeco
