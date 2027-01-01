// Where each version of the game keeps the few things this mod uses. Every routine is checked by its first bytes, so on a version it
// does not know the mod switches itself off and says so, and the game runs as always.
#pragma once
#include <cstdint>
#include <cstring>

struct Routine { uint32_t rva; const char* bytes; };
struct Call { uint32_t site, target; };

struct GameBuild {
    const char* id;

    // of the site
    uint32_t machines, player, items, models;                     // items: the picture's list of things to draw
    uint32_t model_size;
    uint32_t site_name, site_file, site_save;
    bool plain_names;                                             // file and save are plain C strings, no std::string
    uint32_t poses;                                               // 0x160 bytes for each machine
    uint32_t recovery;                                            // the fee for a machine that is sent back

    // of the figure on foot
    uint32_t heading, look_yaw, look_pitch;

    // drawing
    Routine load_model, alloc, release, free_sized;
    Call frame; Routine frame_fn;                                 // runs once for each picture, after the rocks are in its list
    bool frame_gives;                                             // it takes a place for its result before the site

    // the ground
    uint32_t materials, grid;
    Routine ground, cell, set_cell;

    // loose pieces: the game's own rocks, with a shape of ours
    uint32_t rocks, rock_items, physics;
    uint32_t arms;                                                // where the site points to what is known of carrying: carried, grip, squat. 0: in the site itself
    uint32_t carried, density, grip;
    uint32_t squat;                                               // a byte: 1 while the figure bends down for a piece. It loses it when that is cut short
    uint32_t hold;                                                // how far off the hands a carried piece may get, in metres, before it is let go
    uint32_t view, view_at, view_to;                              // what the game takes for the eyes: a byte that it is known, where (4 doubles), which way (4 floats)
    Routine rock_make, rock_remove, rock_drop, body_at, lift_choose, lift;
    Call prompt; Routine prompt_fn;                               // writes "F  pick up the rock"
    uint32_t choice_asked[4];                                     // where lift_choose is called: for the prompt, the lift, the key and the picture
    Call stuck; Routine stuck_fn;                                 // is a piece in the ground, and with how many newtons it holds it. Asked before it is lifted

    Call put_down; Routine put_down_fn;                           // what the player's key does with what is carried. A jump, and it returns whether there was something

    // machines
    int pos_slot;                                                 // a machine's position, in its table of methods
    Routine foot, send_back;

    // trees, standing and lying, and the logs they are cut into. Only the chainsaw needs them: when one of these does not match, only that is off
    uint32_t trees, tree_kinds, tree_limbs, tree_shapes;          // tree_limbs: how the limbs of those that lie hang and break
    Routine tree_stem, tree_cut, tree_shed, tree_gone, tree_roots, tree_log, tree_crown, tree_free, tree_key, body_middle, body_speed, body_hold, vec_free;
    uint32_t tree_size, tree_late, limb_kind;                     // bytes of a tree's record, how much further its later fields stand, and where the kind is in an entry of tree_limbs
    bool limb_table;                                              // tree_limbs is a list with a table of keys, no chain

    // the strip at the foot of the screen and its keys 1 to 8. Only hotbars need them: when one of these does not match, only they are off
    uint32_t belt, belt_keys;                                     // the game's tool in hand; its table of which tool is on which key, 8 bytes for each
    Routine belt_set; Call belt_key;                              // takes a tool in hand, and where a key does that. That one is a jump
    Routine belt_list; uint32_t belt_list_at;                     // what the strip shows
    Routine belt_name; uint32_t belt_name_at[2];                  // the words for one: for its width, and to write it
    Routine belt_icon; uint32_t belt_icon_at[3];                  // draws one: in hand, and the shadow and the lines of the others
};

inline const GameBuild kBuilds[] = {
    { "8bc760ee0dcf",
      0x15760, 0x15C14, 0x16CB0, 0x11A58, 0xC0,
      0x5C78, 0x5D20, 0x5DA0, false,
      0x171B0,
      0x2CB8,

      0x1190, 0x1210, 0x1214,

      { 0xF7D020, "4157415641554154555756534881ec68" },
      { 0x1CFAA80, "5756534883ec20488d42ff4889d34831" },
      { 0x1CFA980, "4883ec28ff15aea65c00904883c428c3" },
      { 0x1CFA990, "e9dbffffff9090909090909090909090" },
      { 0xEACF04, 0xF0E630 }, { 0xF0E630, "5756534883ec30c5f9efc04889cec5fa" }, false,

      0x31B8, 0x3978,
      { 0xD19D00, "c5e057db448b81202c0000c5fa10a124" },
      { 0x8F9FB0, "5756534c8b89580800" },
      { 0x914620, "4157415641554154555756534883ec48" },

      0x11B30, 0x16FE0, 0x4A40, 0, 0x1130C, 0x5C58, 0x11310,
      0x11391, 0x13980, 0x249D8, 8, 0x28,
      { 0xD8CD40, "4157415641554154555756534881ec78" },
      { 0x126E500, "5756534883ec20488d1cd24889d7488b" },
      { 0xE11BA0, "4154555756534881ecc00000008bb90c" },
      { 0x4B4180, "534883ec20488b4228488b5038448944" },
      { 0xE10170, "4157415641554154555756534881ec38" },
      { 0xE112C0, "41564154555756534881ec78010000c5" },
      { 0x128ABBE, 0xE119B0 }, { 0xE119B0, "41565756534883ec384889cb4889d64c" },
      { 0xE11B30, 0xE1134E, 0x124E807, 0x1164EB0 },
      { 0xE1117A, 0x10680C0 }, { 0x10680C0, "4157415641554154555756534881ec28" },
      { 0x124CE1A, 0xE11F40 }, { 0xE11F40, "5756534883ec404889cb83b90c130100" },

      30,
      { 0xD4E440, "4157415641554154555756534881ec58" },
      { 0x10BF3A0, "5756534883ec404989ca4189d34c89c3" },

      0x10960, 0x10828, 0x10A90, 0x10AC8,
      { 0x120BB50, "4157415641554154555756534881ece8" },
      { 0x121FA50, "4157415641554154555756534881ec78" },
      { 0x1218980, "5756534883ec30488b81600901004889" },
      { 0x12202D0, "4154555756534881ece0000000c5f811" },
      { 0x12132A0, "5756534883ec20448b8ac40200004989" },
      { 0x1218810, "5756534881ec20010000c5f811b42410" },
      { 0x1217E60, "4154555756534881ec10010000c5f811" },
      { 0x122BA40, "5756534883ec30488b81587201004889" },
      { 0x19E4FE0, "56534883ec38c5f811742420c5fa5905" },
      { 0x4B5CF0, "534883ec20488b4228488b5038448944" },
      { 0x4B3AC0, "4883ec48488b4128c4c17a6f08c4c17a" },
      { 0x4B3BB0, "56534883ec38488b4128488b58388954" },
      { 0x1CFA970, "e9ab58cdff9090909090909090909090" },
      0x2E0, 0, 0x60, false,

      0xA88, 0x1F50C00,
      { 0xD345C0, "5756534883ec304889cb89d64489c7e8" }, { 0x966BA6, 0xD345C0 },
      { 0x1383390, "4157415641554154555756534883ec48" }, 0x138E8D6,
      { 0x61B10, "80f93b0f872f030000488d154c56cd01" }, { 0x138E956, 0x138F00F },
      { 0x1384220, "5756534881ece0010000c5f811b42460" }, { 0x138F08B, 0x138F45F, 0x138F4AD } },
    { "d92831bb5c11",
      0x11820, 0x11B14, 0x124A0, 0xE460, 0xD8,
      0x3F00, 0x3F90, 0x3FB0, true,
      0x126D8,
      0x1198,

      0x1190, 0x1214, 0x1218,

      { 0xE431E0, "4157415641554154555756534883ec28" },
      { 0x1B24D70, "5756534883ec20488d42ff4889d34831" },
      { 0x1B24C70, "4883ec28ff15eeb35400904883c428c3" },
      { 0x1B24C80, "e9dbffffff9090909090909090909090" },
      { 0xD90857, 0xDFAD00 }, { 0xDFAD00, "555756534883ec58c5f811742440c5c9" }, true,

      0x13E8, 0x1BB8,
      { 0xC39920, "c5d857e4448b81f8100000c5fa109964" },
      { 0x8B6410, "4883ec2889d04189d131d24989c8f7b1" },
      { 0x8B6C00, "41574156555756534883ec580f117424" },

      0xE538, 0x125C8, 0x2C60, 0xDFB0, 0x0, 0x3EE0, 0x10,
      0x91, 0xFA58, 0x132C0, 0x20, 0x40,
      { 0xC7CA50, "4157415641554154555756534881ec88" },
      { 0x11469C0, "5756534883ec20488d1cd24889d7488b" },
      { 0xD00D50, "41554154555756534881ecc800000048" },
      { 0x4EBA30, "56534881eca8000000488b4228488b50" },
      { 0xD01100, "4157415641554154555756534881ec38" },
      { 0xD02370, "4157415641554154555756534881ec78" },
      { 0x1161B0E, 0xD02A80 }, { 0xD02A80, "41565756534883ec384889cb4889d64c" },
      { 0xD02C10, 0xD02409, 0x1133243, 0x105E692 },
      { 0xD02107, 0xF38180 }, { 0xF38180, "4157415641554154555756534881ec38" },
      { 0x113131A, 0xD02140 }, { 0xD02140, "41565756534883ec48488bb1b0df0000" },

      31,
      { 0xC65D40, "4157415641554154555756534881ec68" },
      { 0xD65050, "4154555756534883ec504889ce89d34d" },

      0xDA38, 0xD8F8, 0xDB50, 0xDB88,
      { 0x10F62F0, "4157415641554154555756534881ece8" },
      { 0x110ECC0, "4157415641554154555756534881ecb8" },
      { 0x11057F0, "5756534883ec304889d3488b9138da00" },
      { 0x110E930, "4154555756534881ecd0000000c5f811" },
      { 0x10FE960, "56534883ec284889d68b92e402000048" },
      { 0x11056B0, "5756534881ec20010000c5f811b42410" },
      { 0x1103400, "4154555756534881ec10010000c5f811" },
      { 0x1104960, "5756534883ec30488b81802701004889" },
      { 0x18B9F60, "56534883ec38c5f811742420c5fa5905" },
      { 0x4ED420, "56534883ec68488b4228488b5038488d" },
      { 0x4EAD90, "4883ec58488b4128c4c17a6f08c4c17a" },
      { 0x4EAE90, "5756534883ec40488b4128488b583889" },
      { 0x1B24C60, "e9cb01d8ff9090909090909090909090" },
      0x300, 0x20, 0x100, true,

      0x820, 0x1D2E080,
      { 0xC41360, "415741565756534883ec304889cb89d6" }, { 0x915FFA, 0xC41360 },
      { 0x124E560, "4157415641554154555756534883ec38" }, 0x1268092,
      { 0x5E5F0, "80f93c0f873f030000488d151c65b001" }, { 0x126812E, 0x126884B },
      { 0x1253D10, "5756534881ecd0010000c5f811b42440" }, { 0x12688C1, 0x1268BBA, 0x1268BFD } },
};

inline const GameBuild* FindBuild(const char* id) {
    for (const GameBuild& b : kBuilds) if (id && !strcmp(id, b.id)) return &b;
    return nullptr;
}
inline bool Matches(const uint8_t* game, const Routine& r) {
    auto hex = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
    for (int i = 0; r.bytes[i * 2]; i++)
        if (game[r.rva + i] != hex(r.bytes[i * 2]) * 16 + hex(r.bytes[i * 2 + 1])) return false;
    return true;
}
template <class T> T& At(uintptr_t p) { return *reinterpret_cast<T*>(p); }
