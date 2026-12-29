# v1.3.1
- Spike glow uses a soft gradient (503) instead of the hard white circle (50); hard shapes removed from the glow list.
# v1.3.0
- Reference level: the most common deco pattern around its blocks and spikes is extracted as a template and copied onto your level.
# v1.2.1
- "Katalog" button: renders object sprites with their ids into PNG sheets (geode/autodeco/).
# v1.2.0
- Hand made templates: select your own block/spike deco in the editor, press "Sablon", the mod copies it onto every block/spike (recoloured with the theme palette).
- GD fonts in the window, GD style generate button.
# v1.1.8
- Uses real object ids from the game list: layered block-face design pieces, soft glow sprites on platform tops and behind spikes.
# v1.1.7
- "Liste" button writes every object id + sprite name to the Geode log.
# v1.1.6
- Fix glow toggle crash, grey window with reference on top and prompt at the bottom, additive blending for glow colours, all glow objects, no spike outline copies.
# v1.1.5
- Placement self-check: if the game puts the deco at an offset, it is removed and redone shifted; offset is logged.
# v1.1.4
- Reference-only run, prompt theme beats reference palette, Glow toggle in window, pulse/move keywords, spikes no longer scaled, no extra spikes.
# v1.1.3
- Fix: crash when reopening the window / after reference lookup (dangling WeakRef replaced by an alive flag).
# v1.1.2
- New run replaces the previous deco; outer glow halo; reference by ID skips search; more logging.
# v1.1.1
- Fix: colour channels are applied after object creation (GD crashed in saveActiveColors on Android).
# v1.1.0
- Fix: crash on Generate (removed native undo calls that do not exist on Android); own Undo button.
- Palette of 18 shaded colour channels (200-217), music-synced pulses from editor guidelines, group inheritance, inner design, sparks, balanced float animation.
- Reference level (name or ID) and minimal chat-style window.
