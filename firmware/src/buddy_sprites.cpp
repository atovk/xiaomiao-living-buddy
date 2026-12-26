#include "buddy_sprites.h"

#include <Adafruit_GFX.h>

#include <cmath>
#include <cstring>

#include "ui_draw.h"

namespace {

// 8 DNA line colours, balanced for the panel's blue cast.
constexpr uint16_t SPECIES_INKS[BUDDY_PALETTE_COUNT] = {
    rgb565(244, 186, 122), // Warm Apricot
    rgb565(116, 236, 164), // Mint
    rgb565(246, 150, 174), // Sakura Rose
    rgb565(112, 224, 246), // Ice Cyan
    rgb565(246, 214, 102), // Honey Gold
    rgb565(198, 162, 246), // Soft Lavender
    rgb565(242, 152, 112), // Terracotta Peach
    rgb565(236, 234, 222), // Paper Cream
};

// The six animals are adapted from anthropics/claude-desktop-buddy (MIT), see THIRD_PARTY_NOTICES.md.
using Sprite5 = const char *const[5]; // 5 rows of 11 columns; column 5 is the centre line

namespace sp_cat {
static constexpr Sprite5 IDLE_0   = {"           ", "   /\\_/\\   ", " ( o   o ) ", " (   w   ) ", " (\" )_(\" ) "};
static constexpr Sprite5 IDLE_L   = {"           ", "   /\\_/\\   ", " (o    o ) ", " (   w   ) ", " (\" )_(\" ) "};
static constexpr Sprite5 IDLE_R   = {"           ", "   /\\_/\\   ", " ( o    o) ", " (   w   ) ", " (\" )_(\" ) "};
static constexpr Sprite5 BLINK    = {"           ", "   /\\_/\\   ", " ( -   - ) ", " (   w   ) ", " (\" )_(\" ) "};
static constexpr Sprite5 EAR_L    = {"           ", "   <\\_/\\   ", " ( o   o ) ", " (   w   ) ", " (\" )_(\" ) "};
static constexpr Sprite5 EAR_R    = {"           ", "   /\\_/>   ", " ( o   o ) ", " (   w   ) ", " (\" )_(\" ) "};
static constexpr Sprite5 TAIL_A   = {"           ", "   /\\_/\\   ", " ( o   o ) ", " (   w   ) ", " (\" )_(\" )~"};
static constexpr Sprite5 TAIL_B   = {"           ", "   /\\_/\\   ", " ( o   o ) ", " (   w   ) ", "~(\" )_(\" ) "};
static constexpr Sprite5 SLEEP_A  = {"           ", "           ", "  .-._.-.  ", " ( - . - ) ", " `-------'~"};
static constexpr Sprite5 SLEEP_B  = {"           ", "           ", "  .-._.-.  ", " ( u . u ) ", "`~-------' "};
static constexpr Sprite5 HAPPY_A  = {" \\^     ^/ ", "   /\\_/\\   ", " ( ^   ^ ) ", " (   W   ) ", " (\" )_(\" ) "};
static constexpr Sprite5 HAPPY_B  = {"           ", "   /\\_/\\   ", " ( ^   ^ ) ", "/(   W   )\\", " (\" )_(\" )~"};
static constexpr Sprite5 HIDE     = {"           ", "   /\\_/\\   ", " ( / - \\ ) ", " (   .   ) ", " (\" )_(\" ) "};
static constexpr Sprite5 EAT_OPEN = {"           ", "   /\\_/\\   ", " ( O   O ) ", " (   O   ) ", " (\" )_(\" ) "};
static constexpr Sprite5 CHEW_A   = {"           ", "   /\\_/\\   ", " ( ^   ^ ) ", " (  =w=  ) ", " (\" )_(\" )~"};
static constexpr Sprite5 CHEW_B   = {"           ", "   /\\_/\\   ", " ( ^   ^ ) ", " (  ~W~  ) ", "~(\" )_(\" ) "};
static constexpr Sprite5 DIZZY_A  = {"           ", "  /\\_/\\    ", "( @   @ )  ", "(   ~   )  ", "(\" )_(\" )  "};
static constexpr Sprite5 DIZZY_B  = {"           ", "    /\\_/\\  ", "  ( @   @ )", "  (   ~   )", "  (\" )_(\" )"};
static constexpr Sprite5 SING_A   = {"           ", "   /\\_/\\   ", " ( ^   ^ ) ", "/(   o   )\\", " (\" )_(\" ) "};
static constexpr Sprite5 SING_B   = {"           ", "   /\\_/\\   ", " ( ^   ^ ) ", "\\(   O   )/", " (\" )_(\" )~"};
static constexpr Sprite5 WARM     = {"           ", "   /\\-/\\   ", " (#^   ^#) ", " (   u   ) ", "~(\" )_(\" )~"};
static constexpr Sprite5 SHIVER   = {"           ", "   /\\_/\\   ", " ( >   < ) ", " (  ~~~  ) ", " (\" )_(\" ) "};
} // namespace sp_cat

namespace sp_rabbit {
static constexpr Sprite5 IDLE_0   = {"   (\\_/)   ", "  ( o o )  ", " =(  v  )= ", " (\" )_(\" ) ", "           "};
static constexpr Sprite5 IDLE_L   = {"   (\\_/)   ", "  (o  o )  ", " =(  v  )= ", " (\" )_(\" ) ", "           "};
static constexpr Sprite5 IDLE_R   = {"   (\\_/)   ", "  ( o  o)  ", " =(  v  )= ", " (\" )_(\" ) ", "           "};
static constexpr Sprite5 BLINK    = {"   (\\_/)   ", "  ( - - )  ", " =(  v  )= ", " (\" )_(\" ) ", "           "};
static constexpr Sprite5 EAR_L    = {"   (/_\\)   ", "  ( o o )  ", " =(  v  )= ", " (\" )_(\" ) ", "           "};
static constexpr Sprite5 EAR_R    = {"   (\\_\\)   ", "  ( o o )  ", " =(  v  )= ", " (\" )_(\" ) ", "           "};
static constexpr Sprite5 NOSE_A   = {"   (\\_/)   ", "  ( o o )  ", " =(  ^  )= ", " (\" )_(\" ) ", "           "};
static constexpr Sprite5 NOSE_B   = {"   (\\_/)   ", "  ( o o )  ", " =(  *  )= ", " (\" )_(\" ) ", "           "};
static constexpr Sprite5 SLEEP_A  = {"           ", "   (\\_/)   ", "  ( -.- )  ", " (___zz__) ", "  `\"\"\"\"\"'  "};
static constexpr Sprite5 SLEEP_B  = {"           ", "   (v_v)   ", "  ( -_- )  ", " (__zzz__) ", "  `\"\"\"\"\"'  "};
static constexpr Sprite5 HAPPY_A  = {"  \\(\\_/)/  ", "  ( ^ ^ )  ", " =(  W  )= ", "  ^     ^  ", "           "};
static constexpr Sprite5 HAPPY_B  = {"   (\\_/)   ", " /( ^ ^ )\\ ", " =(  W  )= ", " (\" )_(\" ) ", "           "};
static constexpr Sprite5 HIDE     = {"   (v_v)   ", "  ( /_\\ )  ", " =(  .  )= ", " (\" )_(\" ) ", "           "};
static constexpr Sprite5 EAT_OPEN = {"   (\\_/)   ", "  ( O O )  ", " =(  O  )= ", " (\" )_(\" ) ", "           "};
static constexpr Sprite5 CHEW_A   = {"   (\\_/)   ", "  ( ^ ^ )  ", " =( =w= )= ", " (\" )_(\" ) ", "           "};
static constexpr Sprite5 CHEW_B   = {"   (\\_/)   ", "  ( ^ ^ )  ", " =( ~W~ )= ", " (\" )_(\" ) ", "           "};
static constexpr Sprite5 DIZZY_A  = {"  (\\_/)    ", " ( @ @ )   ", "=(  ~  )=  ", "(\" )_(\" )  ", "           "};
static constexpr Sprite5 DIZZY_B  = {"    (\\_/)  ", "   ( @ @ ) ", "  =(  ~  )=", "  (\" )_(\" )", "           "};
static constexpr Sprite5 SING_A   = {"   (\\_/)   ", " /( ^ ^ )\\ ", " =(  o  )= ", " (\" )_(\" ) ", "           "};
static constexpr Sprite5 SING_B   = {"   (\\_/)   ", " \\( ^ ^ )/ ", " =(  O  )= ", " (\" )_(\" ) ", "           "};
static constexpr Sprite5 WARM     = {"   (\\_/)   ", " (#^   ^#) ", " =(  u  )= ", " (\" )_(\" ) ", "           "};
static constexpr Sprite5 SHIVER   = {"   (\\_/)   ", "  ( > < )  ", " =( ~~~ )= ", " (\" )_(\" ) ", "           "};
} // namespace sp_rabbit

namespace sp_dragon {
static constexpr Sprite5 IDLE_0   = {"           ", " /^\\   /^\\ ", "<  o   o  >", " (  www  ) ", " `-vvvvv-' "};
static constexpr Sprite5 IDLE_L   = {"           ", " /^\\   /^\\ ", "< o    o  >", " (  www  ) ", " `-vvvvv-' "};
static constexpr Sprite5 IDLE_R   = {"           ", " /^\\   /^\\ ", "<  o    o >", " (  www  ) ", " `-vvvvv-' "};
static constexpr Sprite5 BLINK    = {"           ", " /^\\   /^\\ ", "<  -   -  >", " (  www  ) ", " `-vvvvv-' "};
static constexpr Sprite5 WING_A   = {" /^\\   /^\\ ", " \\_/   \\_/ ", "<  o   o  >", " (  www  ) ", " `-vvvvv-' "};
static constexpr Sprite5 WING_B   = {"           ", " \\v/   \\v/ ", "<  o   o  >", " (  www  ) ", " `-vvvvv-' "};
static constexpr Sprite5 PUFF_A   = {"     ~     ", " /^\\   /^\\ ", "<  o   o  >", " (  nnn  ) ", " `-vvvvv-' "};
static constexpr Sprite5 PUFF_B   = {"        o  ", " /^\\   /^\\ ", "<  ^   ^  >", " (  www  )~", " `-vvvvv-' "};
static constexpr Sprite5 SLEEP_A  = {"           ", "           ", "   _____   ", "  (--   )~ ", "  `vvvvv'  "};
static constexpr Sprite5 SLEEP_B  = {"           ", "      o    ", "   _____   ", "  (--   )~~", "  `vvvvv'  "};
static constexpr Sprite5 HAPPY_A  = {" \\^\\   /^/ ", " < ^   ^ > ", "/(  WWW  )\\", " `-vvvvv-' ", "   ^   ^   "};
static constexpr Sprite5 HAPPY_B  = {" /^\\   /^\\ ", "<  ^   ^  >", "\\(  WWW  )/", " `-vvvvv-'~", "           "};
static constexpr Sprite5 HIDE     = {"           ", " /v\\   /v\\ ", "<  / - \\  >", " (   .   ) ", " `-vvvvv-' "};
static constexpr Sprite5 EAT_OPEN = {"           ", " /^\\   /^\\ ", "<  O   O  >", " (  <O>  ) ", " `-vvvvv-' "};
static constexpr Sprite5 CHEW_A   = {"           ", " /^\\   /^\\ ", "<  ^   ^  >", " (  =w=  )~", " `-vvvvv-' "};
static constexpr Sprite5 CHEW_B   = {"           ", " /^\\   /^\\ ", "<  ^   ^  >", "~(  ~W~  ) ", " `-vvvvv-' "};
static constexpr Sprite5 DIZZY_A  = {"           ", "/^\\   /^\\  ", "< @   @  > ", "(  ~~~  )  ", "`-vvvvv-'  "};
static constexpr Sprite5 DIZZY_B  = {"           ", "  /^\\   /^\\", " <  @   @ >", "  (  ~~~  )", "  `-vvvvv-'"};
static constexpr Sprite5 SING_A   = {"           ", " /^\\   /^\\ ", "<  ^   ^  >", "/(   o   )\\", " `-vvvvv-' "};
static constexpr Sprite5 SING_B   = {"           ", " \\^/   \\^/ ", "<  ^   ^  >", "\\(   O   )/", " `-vvvvv-' "};
static constexpr Sprite5 WARM     = {"           ", " /^\\   /^\\ ", "< #^   ^# >", " (  uuu  )~", " `-vvvvv-' "};
static constexpr Sprite5 SHIVER   = {"           ", " /v\\   /v\\ ", "<  >   <  >", " (  ~~~  ) ", " `-vvvvv-' "};
} // namespace sp_dragon

namespace sp_penguin {
static constexpr Sprite5 IDLE_0   = {"   .---.   ", "  ( o>o )  ", " /(     )\\ ", "  `-----'  ", "   J   L   "};
static constexpr Sprite5 IDLE_L   = {"   .---.   ", "  (o> o )  ", " /(     )\\ ", "  `-----'  ", "   J   L   "};
static constexpr Sprite5 IDLE_R   = {"   .---.   ", "  ( o >o)  ", " /(     )\\ ", "  `-----'  ", "   J   L   "};
static constexpr Sprite5 BLINK    = {"   .---.   ", "  ( ->- )  ", " /(     )\\ ", "  `-----'  ", "   J   L   "};
static constexpr Sprite5 WAD_L    = {"   .---.   ", "  ( o>o )  ", "/(     )   ", "  `-----'  ", "  J    L   "};
static constexpr Sprite5 WAD_R    = {"   .---.   ", "  ( o>o )  ", "   (     )\\", "  `-----'  ", "   J    L  "};
static constexpr Sprite5 FLAP     = {"  \\.---./  ", "  ( o>o )  ", "/(       )\\", "  `-----'  ", "   J   L   "};
static constexpr Sprite5 PREEN    = {"   .---.   ", "  ( ^>^ )  ", " /(  v  )\\ ", "  `-----'  ", "   J   L   "};
static constexpr Sprite5 SLEEP_A  = {"           ", "   .---.   ", "  ( -.- )  ", "  (_____)  ", "   ~~~~~   "};
static constexpr Sprite5 SLEEP_B  = {"           ", "   .---.   ", "  ( _._ )  ", "  (_____)  ", "   =====   "};
static constexpr Sprite5 HAPPY_A  = {"  \\^---^/  ", "  ( ^>^ )  ", " /(  W  )\\ ", "  `-----'  ", "   ^   ^   "};
static constexpr Sprite5 HAPPY_B  = {"   .---.   ", " \\( ^>^ )/ ", "  (  W  )  ", "  `-----'  ", "   J   L   "};
static constexpr Sprite5 HIDE     = {"   .---.   ", "  ( /_\\ )  ", "  (     )  ", "  `-----'  ", "   J   L   "};
static constexpr Sprite5 EAT_OPEN = {"   .---.   ", "  ( O>O )  ", " /(  O  )\\ ", "  `-----'  ", "   J   L   "};
static constexpr Sprite5 CHEW_A   = {"   .---.   ", "  ( ^>^ )  ", " /( =w= )\\ ", "  `-----'  ", "   J   L   "};
static constexpr Sprite5 CHEW_B   = {"   .---.   ", "  ( ^>^ )  ", " \\( ~W~ )/ ", "  `-----'  ", "   J   L   "};
static constexpr Sprite5 DIZZY_A  = {"  .---.    ", " ( @>@ )   ", "/(  ~  )   ", " `-----'   ", "  J   L    "};
static constexpr Sprite5 DIZZY_B  = {"    .---.  ", "   ( @>@ ) ", "   (  ~  )\\", "   `-----' ", "    J   L  "};
static constexpr Sprite5 SING_A   = {"   .---.   ", "  ( ^>^ )  ", "/(   o   )\\", "  `-----'  ", "   /   \\   "};
static constexpr Sprite5 SING_B   = {"  \\.---./  ", "  ( ^>^ )  ", " \\(  O  )/ ", "  `-----'  ", "   \\   /   "};
static constexpr Sprite5 WARM     = {"   .---.   ", "  (#^>^#)  ", " /(  u  )\\ ", "  `-----'  ", "   J   L   "};
static constexpr Sprite5 SHIVER   = {"   .---.   ", "  ( >.< )  ", " /( ~~~ )\\ ", "  `-----'  ", "   J   L   "};
} // namespace sp_penguin

namespace sp_robot {
static constexpr Sprite5 IDLE_0   = {"           ", "  .[|||].  ", " [ o   o ] ", " [  ===  ] ", " `-------' "};
static constexpr Sprite5 IDLE_L   = {"           ", "  .[|||].  ", " [o    o ] ", " [  ===  ] ", " `-------' "};
static constexpr Sprite5 IDLE_R   = {"           ", "  .[|||].  ", " [ o    o] ", " [  ===  ] ", " `-------' "};
static constexpr Sprite5 BLINK    = {"           ", "  .[|||].  ", " [ -   - ] ", " [  ===  ] ", " `-------' "};
static constexpr Sprite5 ANT_L    = {"           ", "  .[\\\\\\].  ", " [ o   o ] ", " [  ===  ] ", " `-------' "};
static constexpr Sprite5 ANT_R    = {"           ", "  .[///].  ", " [ o   o ] ", " [  ===  ] ", " `-------' "};
static constexpr Sprite5 BEEP_A   = {"           ", "  .[|||].  ", " [ o   o ] ", " [ -===- ] ", " `-------' "};
static constexpr Sprite5 BEEP_B   = {"     *     ", "  .[|||].  ", " [ ^   ^ ] ", " [ =-=-= ] ", " `-------' "};
static constexpr Sprite5 SLEEP_A  = {"           ", "  .[___].  ", " [ -   - ] ", " [ _____ ] ", " `-------' "};
static constexpr Sprite5 SLEEP_B  = {"           ", "  .[...].  ", " [ .   . ] ", " [ z___z ] ", " `-------' "};
static constexpr Sprite5 HAPPY_A  = {"   \\[*]/   ", "  .[|||].  ", " [ ^   ^ ] ", "/[  WWW  ]\\", " `-------' "};
static constexpr Sprite5 HAPPY_B  = {"    [*]    ", " \\.[|||]./ ", " [ ^   ^ ] ", " [  ===  ] ", "/`-------'\\"};
static constexpr Sprite5 HIDE     = {"           ", "  .[___].  ", " [ [===] ] ", " [  ...  ] ", " `-------' "};
static constexpr Sprite5 EAT_OPEN = {"           ", "  .[|||].  ", " [ O   O ] ", " [  [O]  ] ", " `-------' "};
static constexpr Sprite5 CHEW_A   = {"           ", "  .[|||].  ", " [ ^   ^ ] ", " [ [=w=] ] ", " `-------' "};
static constexpr Sprite5 CHEW_B   = {"           ", "  .[|||].  ", " [ ^   ^ ] ", " [ [~W~] ] ", " `-------' "};
static constexpr Sprite5 DIZZY_A  = {"           ", " .[\\\\\\].   ", "[ @   x ]  ", "[  ~~~  ]  ", "`-------'  "};
static constexpr Sprite5 DIZZY_B  = {"           ", "   .[///]. ", "  [ x   @ ]", "  [  ~~~  ]", "  `-------'"};
static constexpr Sprite5 SING_A   = {"           ", "  .[|||].  ", " [ ^   ^ ] ", "/[   o   ]\\", " `-------' "};
static constexpr Sprite5 SING_B   = {"           ", "  .[|||].  ", " [ ^   ^ ] ", "\\[   O   ]/", " `-------' "};
static constexpr Sprite5 WARM     = {"           ", "  .[|||].  ", " [#^   ^#] ", " [  uuu  ] ", " `-------' "};
static constexpr Sprite5 SHIVER   = {"           ", "  .[!!!].  ", " [ >   < ] ", " [ ~~~~~ ] ", " `-------' "};
} // namespace sp_robot

namespace sp_ghost {
static constexpr Sprite5 IDLE_0   = {"           ", "  .-----.  ", " ( o   o ) ", " |  ___  | ", " ~`~`~`~`~ "};
static constexpr Sprite5 IDLE_L   = {"           ", "  .-----.  ", " (o    o ) ", " |  ___  | ", " ~`~`~`~`~ "};
static constexpr Sprite5 IDLE_R   = {"           ", "  .-----.  ", " ( o    o) ", " |  ___  | ", " `~`~`~`~` "};
static constexpr Sprite5 BLINK    = {"           ", "  .-----.  ", " ( -   - ) ", " |  ___  | ", " ~`~`~`~`~ "};
static constexpr Sprite5 WIG_A    = {"           ", "  .-----.  ", " ( o   o ) ", " |  uuu  | ", " `~`~~~`~` "};
static constexpr Sprite5 WIG_B    = {"           ", "  .-----.  ", " ( o   o ) ", " |  uuu  | ", " ~~`~`~`~~ "};
static constexpr Sprite5 FADE     = {"           ", "  . --- .  ", " . o   o . ", " .  ___  . ", " . `~`~` . "};
static constexpr Sprite5 PEEK     = {"           ", "  .-----.  ", " ( ^   ^ ) ", " |   o   | ", " ~`~`~`~`~ "};
static constexpr Sprite5 SLEEP_A  = {"           ", "  .-----.  ", " ( -   - ) ", " |       | ", " ~`~`~`~`~ "};
static constexpr Sprite5 SLEEP_B  = {"           ", "  . --- .  ", " ( -   - ) ", " .   o   . ", " `~`~~~`~` "};
static constexpr Sprite5 HAPPY_A  = {"  \\*   */  ", "  .-----.  ", " ( ^   ^ ) ", "/|  WWW  |\\", " ~`~`~`~`~ "};
static constexpr Sprite5 HAPPY_B  = {"           ", " /.-----.\\ ", " ( ^   ^ ) ", " |  uuu  | ", " `~`~~~`~` "};
static constexpr Sprite5 HIDE     = {"           ", "  .-----.  ", " ( / - \\ ) ", " |   .   | ", " . . . . . "};
static constexpr Sprite5 EAT_OPEN = {"           ", "  .-----.  ", " ( O   O ) ", " |   O   | ", " ~`~`~`~`~ "};
static constexpr Sprite5 CHEW_A   = {"           ", "  .-----.  ", " ( ^   ^ ) ", " |  =w=  | ", " `~`~~~`~` "};
static constexpr Sprite5 CHEW_B   = {"           ", "  .-----.  ", " ( ^   ^ ) ", " |  ~W~  | ", " ~`~`~`~`~ "};
static constexpr Sprite5 DIZZY_A  = {"           ", " .-----.   ", "( @   @ )  ", "|  ~~~  |  ", "~`~`~`~`~  "};
static constexpr Sprite5 DIZZY_B  = {"           ", "   .-----. ", "  ( @   @ )", "  |  ~~~  |", "  `~`~~~`~`"};
static constexpr Sprite5 SING_A   = {"           ", "  .-----.  ", " ( ^   ^ ) ", "/|   o   |\\", " ~`~`~`~`~ "};
static constexpr Sprite5 SING_B   = {"           ", "  .-----.  ", " ( ^   ^ ) ", "\\|   O   |/", " `~`~~~`~` "};
static constexpr Sprite5 WARM     = {"           ", "  .-----.  ", " (#^   ^#) ", " |  uuu  | ", " ~`~`~`~`~ "};
static constexpr Sprite5 SHIVER   = {"           ", "  .-----.  ", " ( >   < ) ", " |  ~~~  | ", " .~.~.~.~. "};
} // namespace sp_ghost

struct SpeciesBank {
    const char *const *idle[8]; // rest, look left, look right, blink, 4 species quirks
    const char *const *sleep[2];
    const char *const *happy[2];
    const char *const *hide;
    const char *const *eatOpen;
    const char *const *chew[2];
    const char *const *dizzy[2];
    const char *const *sing[2];
    const char *const *warm;
    const char *const *shiver;
    const char *miniBadge;
};

constexpr SpeciesBank SPECIES_BANKS[6] = {
    // 0: Cat
    {
        {sp_cat::IDLE_0, sp_cat::IDLE_L, sp_cat::IDLE_R, sp_cat::BLINK,
         sp_cat::EAR_L, sp_cat::EAR_R, sp_cat::TAIL_A, sp_cat::TAIL_B},
        {sp_cat::SLEEP_A, sp_cat::SLEEP_B},
        {sp_cat::HAPPY_A, sp_cat::HAPPY_B},
        sp_cat::HIDE, sp_cat::EAT_OPEN,
        {sp_cat::CHEW_A, sp_cat::CHEW_B},
        {sp_cat::DIZZY_A, sp_cat::DIZZY_B},
        {sp_cat::SING_A, sp_cat::SING_B},
        sp_cat::WARM, sp_cat::SHIVER,
        "/\\o/\\"
    },
    // 1: Rabbit
    {
        {sp_rabbit::IDLE_0, sp_rabbit::IDLE_L, sp_rabbit::IDLE_R, sp_rabbit::BLINK,
         sp_rabbit::EAR_L, sp_rabbit::EAR_R, sp_rabbit::NOSE_A, sp_rabbit::NOSE_B},
        {sp_rabbit::SLEEP_A, sp_rabbit::SLEEP_B},
        {sp_rabbit::HAPPY_A, sp_rabbit::HAPPY_B},
        sp_rabbit::HIDE, sp_rabbit::EAT_OPEN,
        {sp_rabbit::CHEW_A, sp_rabbit::CHEW_B},
        {sp_rabbit::DIZZY_A, sp_rabbit::DIZZY_B},
        {sp_rabbit::SING_A, sp_rabbit::SING_B},
        sp_rabbit::WARM, sp_rabbit::SHIVER,
        "(\\o/)"
    },
    // 2: Dragon
    {
        {sp_dragon::IDLE_0, sp_dragon::IDLE_L, sp_dragon::IDLE_R, sp_dragon::BLINK,
         sp_dragon::WING_A, sp_dragon::WING_B, sp_dragon::PUFF_A, sp_dragon::PUFF_B},
        {sp_dragon::SLEEP_A, sp_dragon::SLEEP_B},
        {sp_dragon::HAPPY_A, sp_dragon::HAPPY_B},
        sp_dragon::HIDE, sp_dragon::EAT_OPEN,
        {sp_dragon::CHEW_A, sp_dragon::CHEW_B},
        {sp_dragon::DIZZY_A, sp_dragon::DIZZY_B},
        {sp_dragon::SING_A, sp_dragon::SING_B},
        sp_dragon::WARM, sp_dragon::SHIVER,
        "<o_o>"
    },
    // 3: Penguin
    {
        {sp_penguin::IDLE_0, sp_penguin::IDLE_L, sp_penguin::IDLE_R, sp_penguin::BLINK,
         sp_penguin::WAD_L, sp_penguin::WAD_R, sp_penguin::FLAP, sp_penguin::PREEN},
        {sp_penguin::SLEEP_A, sp_penguin::SLEEP_B},
        {sp_penguin::HAPPY_A, sp_penguin::HAPPY_B},
        sp_penguin::HIDE, sp_penguin::EAT_OPEN,
        {sp_penguin::CHEW_A, sp_penguin::CHEW_B},
        {sp_penguin::DIZZY_A, sp_penguin::DIZZY_B},
        {sp_penguin::SING_A, sp_penguin::SING_B},
        sp_penguin::WARM, sp_penguin::SHIVER,
        "(o>o)"
    },
    // 4: Robot
    {
        {sp_robot::IDLE_0, sp_robot::IDLE_L, sp_robot::IDLE_R, sp_robot::BLINK,
         sp_robot::ANT_L, sp_robot::ANT_R, sp_robot::BEEP_A, sp_robot::BEEP_B},
        {sp_robot::SLEEP_A, sp_robot::SLEEP_B},
        {sp_robot::HAPPY_A, sp_robot::HAPPY_B},
        sp_robot::HIDE, sp_robot::EAT_OPEN,
        {sp_robot::CHEW_A, sp_robot::CHEW_B},
        {sp_robot::DIZZY_A, sp_robot::DIZZY_B},
        {sp_robot::SING_A, sp_robot::SING_B},
        sp_robot::WARM, sp_robot::SHIVER,
        "[o_o]"
    },
    // 5: Ghost
    {
        {sp_ghost::IDLE_0, sp_ghost::IDLE_L, sp_ghost::IDLE_R, sp_ghost::BLINK,
         sp_ghost::WIG_A, sp_ghost::WIG_B, sp_ghost::FADE, sp_ghost::PEEK},
        {sp_ghost::SLEEP_A, sp_ghost::SLEEP_B},
        {sp_ghost::HAPPY_A, sp_ghost::HAPPY_B},
        sp_ghost::HIDE, sp_ghost::EAT_OPEN,
        {sp_ghost::CHEW_A, sp_ghost::CHEW_B},
        {sp_ghost::DIZZY_A, sp_ghost::DIZZY_B},
        {sp_ghost::SING_A, sp_ghost::SING_B},
        sp_ghost::WARM, sp_ghost::SHIVER,
        "(o~o)"
    },
};

// Where things attach, in unscaled px / sprite rows.
struct SpeciesAnchor {
    int8_t hatBottomY; // lowest row a head ornament may use, from the sprite top
    uint8_t eyeRow;
    uint8_t eyeColL; // text column of the left / right eye
    uint8_t eyeColR;
};
constexpr SpeciesAnchor ANCHORS[6] = {
    {13, 2, 3, 7}, // Cat: between the ears
    {-1, 1, 4, 6}, // Bunny: on top of the ears
    {15, 2, 3, 7}, // Dragon: between the horns
    {2, 1, 4, 6},  // Penguin
    {7, 2, 3, 7},  // Robot: on the antenna
    {10, 2, 3, 7}, // Ghost
};

bool rowBlank(const char *row) {
    return row[std::strspn(row, " ")] == '\0';
}

void drawRow(Adafruit_GFX &g, int leftX, int y, const char *row, uint16_t ink, uint8_t scale, char from, char to) {
    int first = -1, last = -1;
    char buf[12] = {};
    for (int i = 0; i < 11 && row[i] != '\0'; ++i) {
        buf[i] = (row[i] == from) ? to : row[i];
        if (row[i] != ' ') {
            if (first < 0) first = i;
            last = i;
        }
    }
    if (first < 0) return;
    const int step = 6 * scale;
    eraseRect(g, leftX + first * step, y, (last - first + 1) * step, 8 * scale); // hide scenery behind
    drawText(g, leftX, y, buf, ink, scale);
}

void drawShades(Adafruit_GFX &g, int leftX, int topY, const SpeciesAnchor &a, uint8_t eyeRow, uint8_t scale) {
    const int s = scale;
    const int y = topY + eyeRow * 8 * s;
    const int w = ((a.eyeColR - a.eyeColL) >= 4 ? 11 : 8) * s;
    const int lx = leftX + (a.eyeColL * 6 + 2) * s - w / 2 + s / 2;
    const int rx = leftX + (a.eyeColR * 6 + 2) * s - w / 2 + s / 2;
    for (int x : {lx, rx}) {
        eraseRect(g, x, y, w, 7 * s);
        g.drawRoundRect(x, y, w, 7 * s, 2 * s, INK_WHITE);
        g.drawLine(x + 2 * s, y + 4 * s, x + 4 * s, y + 2 * s, INK_CYAN); // lens glint
    }
    g.drawFastHLine(lx + w, y + 2 * s, rx - lx - w, INK_WHITE);
}

} // namespace

uint16_t paletteInk(uint32_t idx) {
    return SPECIES_INKS[idx % BUDDY_PALETTE_COUNT];
}

uint16_t buddyInk(const BuddyDNA &dna) {
    return paletteInk(dna.paletteIdx);
}

uint16_t dimInk(uint16_t c) {
    return static_cast<uint16_t>(((c >> 1) & 0x7BEFU) + ((c >> 3) & 0x18E3U));
}

const char *buddyBadge(const BuddyDNA &dna) {
    return SPECIES_BANKS[dna.species % 6U].miniBadge;
}

void drawBuddy(Adafruit_GFX &g, const BuddyLook &look) {
    const BuddyDNA &dna = *look.dna;
    const uint8_t sp = dna.species % 6U;
    const SpeciesBank &bank = SPECIES_BANKS[sp];
    const int s = look.scale;
    const uint32_t tick = look.clockMs / BEAT_MS;
    uint16_t ink = look.rainbow ? paletteInk(look.clockMs / 160U) : buddyInk(dna);

    static const uint8_t kIdleSeq[28] = {
        0, 0, 0, 3, 0, 4, 5, 4, 5, 0, 1, 1, 0, 2, 2, 0, 3, 0, 6, 7, 6, 7, 0, 0, 4, 0, 3, 0,
    };
    // DNA eye style replaces the resting eye: round, big shiny, gentle arc.
    static const char kEyes[3] = {'o', 'O', 'n'};

    const char *const *sprite = bank.idle[0];
    int xOff = 0;
    int yOff = -look.lift;
    char eyeFrom = 'o';
    char eyeTo = kEyes[dna.eyeStyle % 3U];

    switch (look.pose) {
    case BuddyPose::SleepingZzz:
        sprite = bank.sleep[(tick / 5U) % 2U];
        ink = dimInk(ink); // same friend, lights down
        eyeTo = 'o';
        break;
    case BuddyPose::YawnStretch: // wide mouth, eyes squeezed shut
        sprite = bank.eatOpen;
        eyeFrom = 'O';
        eyeTo = '-';
        break;
    case BuddyPose::HappyBounce:
    case BuddyPose::PeekabooJump:
    case BuddyPose::BellyPat:
    case BuddyPose::WavingFriend:
    case BuddyPose::EvolvingHalo: {
        static const int8_t kJumpY[4] = {0, -3, -6, -3};
        sprite = bank.happy[(tick / 2U) % 2U];
        yOff += kJumpY[tick % 4U] * s;
        break;
    }
    case BuddyPose::CoverEyes:
        sprite = bank.hide;
        break;
    case BuddyPose::EatingOpen:
        sprite = bank.eatOpen;
        break;
    case BuddyPose::ChewingPuff:
        sprite = bank.chew[tick % 2U];
        break;
    case BuddyPose::DizzyStars:
        sprite = bank.dizzy[(tick / 2U) % 2U];
        break;
    case BuddyPose::SingingNote:
    case BuddyPose::DancingSway:
        sprite = bank.sing[(tick / 2U) % 2U];
        xOff = ((tick % 4U) < 2U ? -2 : 2) * s;
        yOff += ((tick % 2U) == 0U) ? -2 * s : 0;
        eyeFrom = '\0';
        break;
    case BuddyPose::WarmGlow:
        sprite = bank.warm;
        break;
    case BuddyPose::ChillyShiver:
        sprite = bank.shiver;
        xOff = ((look.clockMs / 60U) % 2U) ? 1 : -1;
        break;
    case BuddyPose::CuriousTilt:
        sprite = ((tick / 2U) % 2U == 0U) ? bank.idle[1] : bank.idle[2];
        break;
    default:
        if (look.gazeX <= -2) {
            sprite = bank.idle[1];
        } else if (look.gazeX >= 2) {
            sprite = bank.idle[2];
        } else {
            sprite = bank.idle[kIdleSeq[(tick / 2U) % sizeof(kIdleSeq)]];
        }
        break;
    }

    // Bunny art leaves its last row empty; push it down so its feet touch the ground like the others.
    const int rowShift = (sp == 1U && rowBlank(sprite[4])) ? 8 * s : 0;
    const int topY = look.footY + 1 - 40 * s + rowShift + yOff;
    const int leftX = look.cx + xOff - 33 * s;

    SpeciesAnchor a = ANCHORS[sp];
    if (sp == 2U && (sprite[1][0] == '<' || sprite[1][1] == '<')) { // dino hop frames sit one row higher
        a.eyeRow = 1;
        a.hatBottomY = 7;
    }
    for (int r = 0; r < 5; ++r) {
        const bool eyes = (r == a.eyeRow) && eyeFrom != '\0';
        drawRow(g, leftX, topY + r * 8 * s, sprite[r], ink, look.scale, eyes ? eyeFrom : '\0', eyeTo);
    }

    if (look.shades) {
        drawShades(g, leftX, topY, a, a.eyeRow, look.scale);
    }

    // DNA head ornament, attached to the head and moving with it.
    const bool headBusy = sp != 1U && sp != 3U && sprite[0][5] != ' ';
    if (look.pose != BuddyPose::SleepingZzz && look.pose != BuddyPose::DizzyStars && !headBusy) {
        const Mini &hat = HEAD_TRAITS[dna.headTrait % 6U][(tick / 3U) % 2U];
        drawMini(g, leftX + 33 * s - 3 * s - s / 2, topY + (a.hatBottomY - 6) * s, hat, INK_STAR, look.scale);
    }

    // Little particle that explains the mood.
    const int side = (s >= 2) ? 52 : 30; // clear of the body at either size
    const int headY = topY + 8 * s;
    switch (look.pose) {
    case BuddyPose::SleepingZzz: {
        const int p1 = static_cast<int>(tick % 10U);
        const int p2 = static_cast<int>((tick + 5U) % 10U);
        drawText(g, look.cx + side / 2 + p1, headY - p1 * 2, "z", INK_DIM);
        drawText(g, look.cx + side / 2 + 9 + p2 / 2, headY - 5 - p2 * 2, "Z", INK_WHITE);
        break;
    }
    case BuddyPose::DizzyStars:
        for (int k = 0; k < 3; ++k) { // stars circling above the head
            const float ang = static_cast<float>(look.clockMs) * 0.006f + static_cast<float>(k) * 2.0944f;
            drawSpark(g, look.cx + static_cast<int>(std::cos(ang) * 18.0f * static_cast<float>(s)),
                      headY - 2 + static_cast<int>(std::sin(ang) * 5.0f), k == 0 ? 3 : 2, k & 1 ? INK_STAR : INK_CYAN);
        }
        break;
    case BuddyPose::SingingNote:
    case BuddyPose::DancingSway: {
        const int up = static_cast<int>((look.clockMs / 120U) % 14U);
        drawMini(g, look.cx + side - 4, headY - up, MINI_MUSIC, INK_STAR);
        break;
    }
    case BuddyPose::CuriousTilt:
        drawText(g, look.cx + side - 10, headY - 6, "?", INK_STAR, look.scale);
        break;
    case BuddyPose::EvolvingHalo:
        for (int k = 0; k < 5; ++k) {
            const float ang = static_cast<float>(look.clockMs) * 0.003f + static_cast<float>(k) * 1.2566f;
            drawSpark(g, look.cx + static_cast<int>(std::cos(ang) * 30.0f * static_cast<float>(s)),
                      topY + 18 * s + static_cast<int>(std::sin(ang) * 16.0f * static_cast<float>(s)), 2, INK_STAR);
        }
        break;
    default:
        if (look.stage >= static_cast<uint8_t>(GrowthStage::StarBuddy)) {
            // Grown-up Star Buddy: one quiet twinkle that changes shoulder with every breath.
            const int dx = breathOn(look.clockMs) ? -side + 4 : side - 4;
            const int r = 1 + static_cast<int>((look.clockMs / 300U) % 3U);
            drawSpark(g, look.cx + dx, headY - 4, r, INK_STAR);
        }
        break;
    }
}
