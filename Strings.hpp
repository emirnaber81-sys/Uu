#pragma once
#include <Geode/Geode.hpp>
#include <string>
#include <unordered_map>

// UI strings. Turkish text is intentionally ASCII-only because GD's bitmap fonts miss s/g/i with cedilla/breve/dot.
namespace autodeco {

inline std::string tr(char const* key) {
    using geode::Mod;
    static const std::unordered_map<std::string, std::pair<char const*, char const*>> table = {
        // key                 Turkish (ASCII)                                  English
        {"title",        {"AI Deco",                                        "AI Deco"}},
        {"generate",     {"Dekor Olustur",                                  "Generate"}},
        {"undo",         {"Geri al",                                        "Undo"}},
        {"test",         {"Test (obje eklemez)",                            "Test (adds nothing)"}},
        {"prompt_hint",  {"Nasil bir level istiyorsun? orn: cehennem temali volkanik level",
                          "Describe the level, e.g. hell themed volcanic level"}},
        {"ref_hint",     {"Referans level (istege bagli): isim veya ID",    "Reference level (optional): name or ID"}},
        {"ready",        {"Hazir.",                                         "Ready."}},
        {"no_objects",   {"Levelde blok/spike bulunamadi.",                 "No blocks/spikes found in the level."}},
        {"empty_prompt", {"Once ne istedigini yaz.",                        "Please describe what you want first."}},
        {"searching",    {"Referans level araniyor...",                     "Looking up the reference level..."}},
        {"ref_failed",   {"Referans level bulunamadi, devam ediliyor.",     "Reference level not found, continuing."}},
        {"asking_ai",    {"AI levelini inceliyor...",                       "AI is studying your level..."}},
        {"offline",      {"API key yok: yerlesik stil kullanildi.",         "No API key: built-in style used."}},
        {"ai_failed",    {"AI hatasi, yerlesik stil kullanildi: ",          "AI failed, built-in style used: "}},
        {"ai_bad_json",  {"AI cevabi anlasilamadi, yerlesik stil kullanildi.", "AI reply unreadable, built-in style used."}},
        {"applied",      {"Hazir! Pencereyi kapatinca gorursun. ",          "Done! Close this window to see it. "}},
        {"undone",       {"Geri alindi, silinen obje: ",                    "Undone, removed objects: "}},
        {"no_beats",     {" | Pulse yok: levelde guideline yok (ayarlardan BPM girebilirsin)",
                          " | No pulses: level has no guidelines (set a BPM in settings)"}},
        {"glow_on",      {"Glow: acik",                                    "Glow: on"}},
        {"glow_off",     {"Glow: kapali",                                  "Glow: off"}},
        {"dump",         {"Liste",                                         "List"}},
        {"dump_done",    {"Obje listesi log a yazildi: ",                  "Object list written to the log: "}},
        {"tpl_block",    {"Sablon: blok",                                  "Template: block"}},
        {"tpl_spike",    {"Sablon: diken",                                 "Template: spike"}},
        {"tpl_clear",    {"Sablonlari sil",                                "Clear templates"}},
        {"tpl_none_sel", {"Once editorde dekoru ve bir blogu/dikeni sec.", "Select the deco and one block/spike first."}},
        {"tpl_no_anchor",{"Secimde bir blok (veya diken) de olmali.",      "The selection must include a block (or spike)."}},
        {"tpl_saved",    {"Sablon kaydedildi, parca sayisi: ",             "Template saved, pieces: "}},
        {"tpl_cleared",  {"Sablonlar silindi.",                            "Templates cleared."}},
        {"catalog",      {"Katalog",                                       "Catalog"}},
        {"tpl_ref",      {" | Referanstan sablon (blok/diken parca): ",    " | Template from reference (block/spike pieces): "}},
        {"busy",         {"Zaten calisiyor...",                             "Already working..."}},
        {"p_hell",       {"Cehennem",                                       "Hell"}},
        {"p_ice",        {"Buz",                                            "Ice"}},
        {"p_space",      {"Uzay",                                           "Space"}},
        {"p_neon",       {"Neon",                                           "Neon"}},
    };
    auto it = table.find(key);
    if (it == table.end()) return key;
    bool en = Mod::get()->getSettingValue<std::string>("language") == "en";
    return en ? it->second.second : it->second.first;
}

} // namespace autodeco
