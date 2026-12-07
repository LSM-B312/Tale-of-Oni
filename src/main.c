
/* ONI - Capstone, demo-ready version.
 * Portable C99; terminal input/output can later be redirected to UART.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>

#define MAP_WIDTH 25
#define MAP_HEIGHT 9

typedef enum { MAIN_MENU, CHARACTER_CREATION, LORE, EXPLORATION,
    COMBAT, DIALOGUE, PUZZLE, GATE_ONE, PALACE_GATE,
    INVENTORY, ENDING, GAME_OVER, DEMO_MENU, QUIT } GameState;

typedef enum { BATTLEFIELD_ONE, HIDDEN_FIELD, BATTLEFIELD_TWO,
    PALACE_COURTYARD } Room;

typedef enum { STRONG, WISE, CURSED } Path;

typedef struct {
    char name[30];
    Path path;
    int health, maxHealth, difficulty, attackDamage, puzzlePenalty, hints;
    int sword, shield, shieldHits, shieldAwarded, potion, potionCollected;
    int enemyOneDefeated, enemyTwoDefeated;
    int gateOneUnlocked, palaceGateUnlocked;
    int trust[3], x, y;
    Room room;
} Player;

static Player player, savedPlayer;
static GameState state = MAIN_MENU;
static int saveExists, currentNPC;
static int demoMode;
static char map[MAP_HEIGHT][MAP_WIDTH + 1];
static const char *roomNames[] = {
    "BATTLEFIELD I", "HIDDEN FIELD", "BATTLEFIELD II", "PALACE COURTYARD"
};

static const char *witnessNames[] = {
    "The General", "The Woman", "The Reverend"
};

/* Two independent cycles, with the witness order reversed:
 * General: horn < banner; shrine fire < surrender flag removed.
 * Woman: banner < prayer; gate collapse < shrine fire.
 * Reverend: prayer < horn; flag removed < gate collapse.
 * Every pair is consistent; all three together are not.
 */
static const char *testimonies[] = {
    "I once commanded the warriors you slaughtered. From the ridge, I watched "
    "you sound your war horn before raising your family's banner. You laughed as "
    "our ranks broke, with the excitement of a man who felt truly alive. When "
    "the fighting reached the village, I saw the shrine catch fire before our "
    "surrender flag disappeared. Even when victory was within your grasp, you "
    "continued. Perhaps you fought for someone you loved, or for something "
    "greater than yourself. But were those simply reasons to justify something "
    "you already desired? Tell me, Oni, when the fighting ends and your sword is "
    "laid to rest, what remains of you?",

    "I fled with my children when your attack began. My husband stayed behind, "
    "and I have not seen him since. Through the smoke, I watched you raise your "
    "family's banner before kneeling in prayer. You held that cloth as though it "
    "belonged to someone you had lost. Later, I heard the village gate collapse. "
    "The shrine did not catch fire until afterward. I wonder whether I would "
    "become like you if everything I loved were taken from me. Perhaps you "
    "fought to protect something precious, only to become the very thing others "
    "needed protection from. Remember, Oni, every life you took belonged to "
    "someone who was loved.",

    "I was tending to the wounded when I witnessed you kneel in prayer before "
    "sounding your war horn. You rose with the conviction of a man who believed "
    "himself an instrument of a higher power. Later, while carrying a wounded "
    "man to safety, I saw our surrender flag being removed. The village gate "
    "collapsed shortly afterward. I have known righteous men who committed "
    "terrible deeds, and wicked men who believed themselves righteous. Perhaps "
    "you sought divine purpose, or comfort for something you had lost. I cannot "
    "tell you what your creator intended, Oni. But take care that your purpose "
    "is not merely your own desire wearing the mask of divine will."
};

static void importantMessage(const char *message)
{
    printf("\n| %s |\n\n", message);
    fflush(stdout);
}

/* ASCII artwork uses plain terminal characters for UART compatibility. */
static void potionArt(void)
{
    puts("      _____\n"
         "     |_____|\n"
         "      |   |\n"
         "      |   |\n"
         "     /     \\\n"
         "    /       \\\n"
         "    |~~~~~~~|\n"
         "    |   +   |\n"
         "    |  +++  |\n"
         "    |   +   |\n"
         "    \\_______/\n"
         "  HEALTH POTION");
}

static void swordArt(void)
{
    puts("        ^\n"
         "       / \\\n"
         "      /   \\\n"
         "      |   |\n"
         "      |   |\n"
         "      |   |\n"
         "      |   |\n"
         "      |   |\n"
         "   ___|___|___\n"
         "   \\_________/\n"
         "       | |\n"
         "       | |\n"
         "       |_|\n"
         "      SWORD");
}

static void shieldArt(void)
{
    puts("   ___________\n"
         "  /           \\\n"
         "  |     +     |\n"
         "  |    +++    |\n"
         "  |     +     |\n"
         "  |     +     |\n"
         "  \\           /\n"
         "   \\         /\n"
         "    \\       /\n"
         "     \\     /\n"
         "      \\___/\n"
         "      SHIELD");
}

static char readInput(void)
{
    char input[64];
    int c, i = 0;
    if (demoMode && state != DEMO_MENU && state != CHARACTER_CREATION) puts("T. Demo shortcuts");
    printf("\nEnter your choice: ");
    fflush(stdout);
    if (!fgets(input, sizeof input, stdin)) {
        state = QUIT;
        return '\0';
    }
    if (!strchr(input, '\n'))
        while ((c = getchar()) != '\n' && c != EOF) {}
    while (input[i] == ' ' || input[i] == '\t') i++;
    c = toupper((unsigned char)input[i]);
    if (demoMode && c == 'T' && state != DEMO_MENU && state != CHARACTER_CREATION) state = DEMO_MENU;
    return (char)c;
}

/* Unbiased percentage rolls from the standard C pseudorandom generator. */
static int chance(int percent)
{
    unsigned long range = (unsigned long)RAND_MAX + 1UL;
    unsigned long limit = range - range % 100UL;
    unsigned long value;
    do { value = (unsigned long)rand(); } while (value >= limit);
    return value % 100UL < (unsigned long)percent;
}

static void changeRoom(Room room, int x, int y)
{
    player.room = room;
    player.x = x;
    player.y = y;
    state = EXPLORATION;
}

static void mainMenu(void)
{
    puts("\n=================================\n"
         "           Tale of ONI\n"
         "=================================\n"
         "1. Start Game\n2. Continue\n3. Quit\n4. Demo Mode");
    switch (readInput()) {
        case '1': state = CHARACTER_CREATION; break;
        case '2':
            if (saveExists) {
                player = savedPlayer;
                state = EXPLORATION;
                importantMessage("Game resumed!");
            } else importantMessage("No saved game found.");
            break;
        case '3': state = QUIT; break;
        case '4': demoMode = 1; state = CHARACTER_CREATION; break;
        default: if (state != QUIT) puts("Invalid choice."); break;
    }
}

static void initializePlayer(Path path)
{
    int i;
    memset(&player, 0, sizeof player);
    player.path = path;
    player.difficulty = player.path == CURSED ? 2 : 1;
    player.maxHealth = player.path == STRONG ? 100 :
                       player.path == WISE ? 75 : 50;
    player.attackDamage = player.path == STRONG ? 15 : 10;
    player.puzzlePenalty = player.path == CURSED ? 15 : 5;
    player.hints = player.path == STRONG ? 1 : player.path == WISE ? 3 : 0;
    player.shield = player.path == STRONG;
    strcpy(player.name, player.path == STRONG ? "Oni the Strong" :
           player.path == WISE ? "Oni the Wise" : "Oni the Cursed");
    player.health = player.maxHealth;
    player.room = BATTLEFIELD_ONE;
    player.x = player.y = 2;
    for (i = 0; i < 3; i++) player.trust[i] = -1;
}

static void characterCreation(void)
{
    char choice;
    puts("\n=================================\n"
         "        CHOOSE YOUR PATH\n"
         "=================================\n\n"
         "1. Oni the Strong\n"
         "* This character has an advantage against enemies.\n\n"
         "2. Oni the Wise\n"
         "* This character has an advantage against riddles.\n\n"
         "3. Oni the Cursed\n"
         "* This character is cursed. He has no advantages.");
    fflush(stdout);
    choice = readInput();
    if (state == QUIT || state == DEMO_MENU) return;
    if (choice < '1' || choice > '3') {
        puts("Invalid choice.");
        return;
    }
    initializePlayer((Path)(choice - '1'));
    printf("\n| You have chosen %s! |\n", player.name);
    state = demoMode ? DEMO_MENU : LORE;
}

static void openingLore(void)
{
    puts("\n=================================\n"
         "         THE AFTERMATH\n"
         "=================================\n");
    puts("The battlefield lay silent, its soil stained by the blood of a fallen "
         "people. Oni stood among the ruins, his hands trembling as the rage "
         "that had consumed him finally faded. He remembered the clash of steel "
         "and the cries of the fallen, but the reason for his merciless onslaught "
         "had become lost within his bloodlust. Three isolated memories remained: "
         "a single blast of his war horn, the raising of his family banner, and "
         "one moment kneeling in prayer. He also remembered the village "
         "gate falling, the shrine catching fire, and the white surrender "
         "flag being removed from its pole, never raised again. The order "
         "of those later events escaped him too. Beyond the battlefield stood a "
         "palace where survivors of the massacre had sought refuge. With his "
         "memories fractured and his purpose uncertain, Oni began his journey "
         "toward the palace, seeking to understand the man he had become.");
    puts("\n1. Continue");
    if (readInput() == '1') changeRoom(BATTLEFIELD_ONE, 2, 2);
}

static void displayTrust(void)
{
    int i;
    puts("\nWITNESS TRUST");
    for (i = 0; i < 3; i++)
        printf("%s: %s\n", witnessNames[i],
               player.trust[i] == 1 ? "Trusted" :
               player.trust[i] == 0 ? "Distrusted" : "Undecided");
}

static void witnessDialogue(void)
{
    char choice;
    printf("\n=================================\n"
           "           TESTIMONY\n"
           "=================================\n"
           "%-22s %s\n", player.name, witnessNames[currentNPC]);
    puts("    O                        X\n"
         "   /|\\                      /|\\\n"
         "   / \\                      / \\");
    printf("\n%s:\n%s\n", witnessNames[currentNPC], testimonies[currentNPC]);
    for (;;) {
        printf("\nCurrent decision: %s\n",
               player.trust[currentNPC] == 1 ? "Trusted" :
               player.trust[currentNPC] == 0 ? "Distrusted" : "Undecided");
        puts("Do you believe this testimony?\n"
             "Y. Trust\nN. Distrust\n0. Return without changing decision");
        choice = readInput();
        if (state == QUIT || state == DEMO_MENU) return;
        if (choice == '0') break;
        if (choice == 'Y' || choice == 'N') {
            player.trust[currentNPC] = choice == 'Y';
            printf("\n| %s: %s |\n", witnessNames[currentNPC],
                   choice == 'Y' ? "Trusted" : "Distrusted");
            break;
        }
        puts("Invalid choice.");
    }
    state = EXPLORATION;
}

static void displayStats(void)
{
    printf("\nCharacter: %s\nHealth: %d/%d\nDifficulty: %s\n",
           player.name, player.health, player.maxHealth,
           player.difficulty == 2 ? "Hard" : "Normal");
}

static void createMap(void)
{
    int x, y, defeated, unlocked;
    for (y = 0; y < MAP_HEIGHT; y++) {
        for (x = 0; x < MAP_WIDTH; x++)
            map[y][x] = (x == 0 || x == MAP_WIDTH-1 ||
                         y == 0 || y == MAP_HEIGHT-1) ? '#' : '.';
        map[y][MAP_WIDTH] = '\0';
    }
    switch (player.room) {
        case BATTLEFIELD_ONE:
        case BATTLEFIELD_TWO:
            /* Gate enclosure touches the right boundary.
               Enemy occupies the only opening. */
            for (x = 18; x < MAP_WIDTH-1; x++) {
                map[2][x] = '#';
                map[6][x] = '#';
            }
            map[3][18] = '#';
            map[5][18] = '#';
            defeated = player.room == BATTLEFIELD_ONE ?
                       player.enemyOneDefeated : player.enemyTwoDefeated;
            unlocked = player.room == BATTLEFIELD_ONE ?
                       player.gateOneUnlocked : player.palaceGateUnlocked;
            map[4][18] = defeated ? '.' : 'E';
            map[4][22] = unlocked ? 'D' : 'G';
            if (player.room == BATTLEFIELD_ONE) {
                if (!player.potionCollected) map[4][6] = 'P';
                map[6][3] = 'H';
            } else {
                map[2][7] = map[2][8] = '#';
                map[4][3] = map[4][4] = '#';
                map[5][12] = map[5][13] = '#';
                map[7][2] = 'D';
            }
            break;
        case HIDDEN_FIELD:
            map[2][5] = map[3][8] = map[5][18] = map[6][15] = 'T';
            map[3][14] = 'N';
            if (!player.sword) map[3][16] = 'S';
            if (player.path == CURSED && !player.shieldAwarded) map[4][14] = 'A';
            map[7][2] = 'D';
            break;
        case PALACE_COURTYARD:
            map[3][5] = 'G';
            map[3][12] = 'W';
            map[3][19] = 'R';
            map[5][5] = map[5][6] = map[5][18] = map[5][19] = '#';
            map[7][2] = 'D';
            map[7][21] = 'B';
            break;
    }
}

static void displayMap(void)
{
    int x, y;
    createMap();
    printf("\n=================================\n%s\n"
           "=================================\n", roomNames[player.room]);
    displayStats();
    puts("");
    for (y = 0; y < MAP_HEIGHT; y++) {
        for (x = 0; x < MAP_WIDTH; x++)
            putchar(x == player.x && y == player.y ? 'O' : map[y][x]);
        putchar('\n');
    }
    puts("\nMAP LEGEND\nO = Oni       # = Wall\n. = Ground    D = Door");
    switch (player.room) {
        case BATTLEFIELD_ONE: puts("E = Enemy     P = Potion\nH = Hidden Field\nG = Locked Gate"); break;
        case BATTLEFIELD_TWO: puts("E = Enemy     G = Locked Gate"); break;
        case HIDDEN_FIELD:
            puts("N = Mysterious Man\nS = Sword     T = Tree");
            if (player.path == CURSED) puts("A = Shield");
            break;
        case PALACE_COURTYARD:
            puts("G = The General\nW = The Woman\nR = The Reverend\nB = Back Door");
            displayTrust();
            break;
    }
    puts("\nCONTROLS\nW = Up        S = Down\nA = Left      D = Right\n"
         "E = Interact  I = Inventory");
    puts(demoMode ? "M = Demo menu" : "M = Save and return to menu");
}

static void movePlayer(int dx, int dy)
{
    int x = player.x + dx, y = player.y + dy;
    if (x < 0 || x >= MAP_WIDTH || y < 0 || y >= MAP_HEIGHT) return;
    if (map[y][x] == '#' || map[y][x] == 'T')
        puts("Your path is blocked.");
    else if (map[y][x] != '.')
        puts("Press E to interact with this object.");
    else {
        player.x = x;
        player.y = y;
    }
}

/* Both the walls and this check prevent skipping mandatory combat. */
static void approachGate(void)
{
    int first = player.room == BATTLEFIELD_ONE;
    if (first ? !player.enemyOneDefeated : !player.enemyTwoDefeated) {
        importantMessage("Defeat the battlefield enemy first!");
        return;
    }
    if (first ? player.gateOneUnlocked : player.palaceGateUnlocked)
        changeRoom(first ? BATTLEFIELD_TWO : PALACE_COURTYARD, 2, 6);
    else state = first ? GATE_ONE : PALACE_GATE;
}

static void interactWithTile(int x, int y)
{
    if (player.room == PALACE_COURTYARD && y == 3 &&
        (x == 5 || x == 12 || x == 19)) {
        currentNPC = x == 5 ? 0 : x == 12 ? 1 : 2;
        state = DIALOGUE;
        return;
    }
    switch (map[y][x]) {
        case 'E':
            state = COMBAT;
            break;
        case 'P':
            player.potion++;
            player.potionCollected = 1;
            importantMessage("You collected a health potion!");
            potionArt();
            break;
        case 'H':
            importantMessage("You discovered the Hidden Field!");
            changeRoom(HIDDEN_FIELD, 2, 6);
            break;
        case 'G':
            approachGate();
            break;
        case 'N':
            if (player.room == HIDDEN_FIELD) state = PUZZLE;
            else {
                currentNPC = x == 5 ? 0 : x == 12 ? 1 : 2;
                state = DIALOGUE;
            }
            break;
        case 'S': case 'A':
            importantMessage("Speak to the mysterious man to earn this item.");
            break;
        case 'D':
            switch (player.room) {
                case BATTLEFIELD_ONE: approachGate(); break;
                case HIDDEN_FIELD: changeRoom(BATTLEFIELD_ONE, 3, 5); break;
                case BATTLEFIELD_TWO:
                    if (x == 2) changeRoom(BATTLEFIELD_ONE, 21, 4);
                    else approachGate();
                    break;
                case PALACE_COURTYARD:
                    changeRoom(BATTLEFIELD_TWO, 21, 4);
                    break;
            }
            break;
        case 'B':
            if (player.room == PALACE_COURTYARD) state = ENDING;
            break;
    }
}

static void interact(void)
{
    const int dx[] = {0, 0, -1, 1}, dy[] = {-1, 1, 0, 0};
    int tx[4], ty[4], n = 0, i, x, y;
    char tile, choice;
    for (i = 0; i < 4; i++) {
        x = player.x + dx[i]; y = player.y + dy[i];
        if (x < 0 || x >= MAP_WIDTH || y < 0 || y >= MAP_HEIGHT) continue;
        tile = map[y][x];
        if (tile != '.' && tile != '#' && tile != 'T') {
            tx[n] = x; ty[n++] = y;
        }
    }
    if (!n) { puts("Nothing nearby to interact with."); return; }
    if (n == 1) { interactWithTile(tx[0], ty[0]); return; }
    puts("Choose an object:");
    for (i = 0; i < n; i++)
        printf("%d. %c at (%d, %d)\n", i+1, map[ty[i]][tx[i]], tx[i], ty[i]);
    choice = readInput();
    i = choice - '1';
    if (state != QUIT && i >= 0 && i < n) interactWithTile(tx[i], ty[i]);
}

static void saveGame(void)
{
    if (demoMode) { state = DEMO_MENU; return; }
    savedPlayer = player;
    saveExists = 1;
    state = MAIN_MENU;
    importantMessage("Game saved for this session!");
}

static void exploration(void)
{
    displayMap();
    switch (readInput()) {
        case 'W': movePlayer(0, -1); break;
        case 'S': movePlayer(0, 1); break;
        case 'A': movePlayer(-1, 0); break;
        case 'D': movePlayer(1, 0); break;
        case 'E': interact(); break;
        case 'I': state = INVENTORY; break;
        case 'M': saveGame(); break;
        case 'T': if (!demoMode) puts("Invalid control."); break;
        default: if (state != QUIT) puts("Invalid control."); break;
    }
}

static int potionEligible(void)
{
    return player.potion > 0 && player.health > 0 &&
           player.health * 2 <= player.maxHealth;
}

static void usePotion(void)
{
    int heal = (player.maxHealth + 1) / 2;
    if (!potionEligible()) return;
    player.health += heal;
    if (player.health > player.maxHealth) player.health = player.maxHealth;
    player.potion--;
    printf("\n| Health potion consumed! Restored %d HP. |\n", heal);
}

static void inventory(void)
{
    puts("\n========== INVENTORY ==========");
    printf("Potions: %d\nSword: %s\nShield: %s\nHints: %d\n",
           player.potion, player.sword ? "Collected" : "Not collected",
           player.shield ? "Equipped" : "None", player.hints);
    if (player.shield && player.path == CURSED)
        printf("Shield durability: %d/5\n", player.shieldHits);
    if (player.potion > 0) potionArt();
    if (player.sword) swordArt();
    if (player.shield) shieldArt();
    /* Potions are only consumed as part of a defensive combat turn. */
    puts("Potions can be used while defending in combat at half health or less.\n"
         "1. Return to map");
    if (readInput() == '1') state = EXPLORATION;
}

static void damagePlayer(int damage)
{
    player.health -= damage;
    if (player.health < 0) player.health = 0;
    printf("\n| Oni takes %d damage! |\n", damage);
}

static void combat(void)
{
    int first = player.room == BATTLEFIELD_ONE;
    int hard = player.difficulty == 2;
    int enemyMax = first ? (hard ? 30 : 20) : (hard ? 60 : 40);
    int enemyHP = enemyMax, enemyShield = 2;
    int enemyDamage = first ? (hard ? 10 : 5) : (hard ? 15 : 10);
    int attack = player.attackDamage + (player.sword ? 15 : 0);
    int enemyAttacks;
    char choice;
    importantMessage("A one-on-one battle begins!");
    while (player.health > 0 && enemyHP > 0 && state == COMBAT) {
        puts("\n========== COMBAT ==========");
        printf("%s                 Enemy %s\n", player.name, first ? "I" : "II");
        puts("    O                        E\n"
             "   /|\\                      /|\\\n"
             "   / \\                      / \\");
        printf("Oni HP: %d/%d | Enemy HP: %d/%d\n",
               player.health, player.maxHealth, enemyHP, enemyMax);
        printf("Enemy shield: %d/2\n", enemyShield);
        if (player.shield) {
            if (player.path == STRONG) puts("Oni shield: Unbreakable");
            else printf("Oni shield: %d/5\n", player.shieldHits);
        } else puts("Oni defense: Dodge (75%)");
        printf("Potions: %d\n1. Attack\n2. %s\n", player.potion,
               player.shield ? "Block" : "Dodge");
        choice = readInput();
        if (state == QUIT || state == DEMO_MENU) return;
        if (choice != '1' && choice != '2') { puts("Invalid choice."); continue; }

        if (choice == '2' && potionEligible()) {
            char answer;
            importantMessage("Your health is at or below 50%!");
            do {
                puts("Consume a potion before defending? (Y/N)");
                answer = readInput();
                if (state == QUIT || state == DEMO_MENU) return;
            } while (answer != 'Y' && answer != 'N');
            if (answer == 'Y') usePotion();
        }

        enemyAttacks = chance(hard ? 50 : 40);
        if (choice == '1') {
            if (enemyAttacks) {
                importantMessage("Both combatants attack simultaneously!");
                if (chance(50)) {
                    importantMessage("Oni wins the clash!");
                    enemyHP -= attack;
                    printf("| Enemy takes %d damage! |\n", attack);
                } else {
                    importantMessage("The enemy wins the clash!");
                    damagePlayer(enemyDamage);
                }
            } else if (enemyShield > 0) {
                enemyShield--;
                importantMessage(enemyShield ? "The enemy blocks your attack!" :
                                 "The enemy's shield has shattered!");
            } else {
                importantMessage("The enemy attempts to block without a shield!");
                enemyHP -= attack;
                printf("| Enemy takes %d damage! |\n", attack);
            }
        } else if (!enemyAttacks) {
            importantMessage("Both combatants defend. No damage dealt.");
        } else if (player.shield) {
            importantMessage("Oni successfully blocks the attack!");
            if (player.path == CURSED && --player.shieldHits == 0) {
                player.shield = 0;
                importantMessage("Oni's shield has shattered! Dodge is now available.");
            }
        } else if (chance(75)) {
            importantMessage("Oni successfully dodges the attack!");
        } else {
            importantMessage("Oni failed to dodge!");
            damagePlayer(enemyDamage);
        }
    }
    if (state == QUIT || state == DEMO_MENU) return;
    if (player.health <= 0) {
        state = GAME_OVER;
    } else if (enemyHP <= 0) {
        if (first) player.enemyOneDefeated = 1;
        else player.enemyTwoDefeated = 1;
        player.potion++;
        importantMessage("Enemy defeated!");
        importantMessage("You received a health potion!");
        potionArt();
        importantMessage("The path to the gate is now clear!");
        state = EXPLORATION;
    }
}

/* Working preliminary riddles; text can be changed during the puzzle phase.
   Correct guesses award equipment or unlock gates; failed guesses cost HP. */
static int riddle(const char *question, const char *options, char correct,
                  const char *hint)
{
    char answer;
    for (;;) {
        printf("\n%s\n%s\nH. Ask for a hint\n0. Return to map\n", question, options);
        answer = readInput();
        if (state == QUIT || state == DEMO_MENU || answer == '0') return 0;
        if (answer == 'H') {
            if (player.hints > 0) {
                player.hints--;
                printf("| Hint: %s |\n", hint);
            } else importantMessage("No hints remaining.");
        } else if (answer >= '1' && answer <= '3') {
            if (answer == correct) {
                importantMessage("Correct answer!");
                return 1;
            }
            importantMessage("Incorrect answer!");
            damagePlayer(player.puzzlePenalty);
            if (!player.health) { state = GAME_OVER; return 0; }
        } else puts("Invalid choice.");
    }
}

static void hiddenPuzzle(void)
{
    if (player.sword && (player.path != CURSED || player.shieldAwarded)) {
        importantMessage("I have nothing else to offer you.");
        state = EXPLORATION;
        return;
    }
    if (!player.sword && riddle("Mysterious man: What has keys but opens no locks?",
        "1. A piano\n2. A castle\n3. A sword", '1', "It makes music.")) {
        player.sword = 1;
        importantMessage("You earned a sword! Attack damage +15.");
        swordArt();
    }
    if (state == QUIT || state == DEMO_MENU || state == GAME_OVER) return;
    if (player.path == CURSED && player.sword && !player.shieldAwarded) {
        puts("The mysterious man offers a harder riddle for a shield.");
        if (riddle("What can be measured but has no length, weight or width?",
                   "1. Stone\n2. Time\n3. Iron", '2', "It passes every moment.")) {
            player.shield = player.shieldAwarded = 1;
            player.shieldHits = 5;
            importantMessage("You earned a shield with five blocked hits!");
            shieldArt();
        }
    }
    if (state != QUIT && state != DEMO_MENU && state != GAME_OVER) state = EXPLORATION;
}

static void gatePuzzle(int first)
{
    int success;
    if (first ? !player.enemyOneDefeated : !player.enemyTwoDefeated) {
        importantMessage("Defeat the battlefield enemy first!");
        state = EXPLORATION;
        return;
    }
    if (first)
        success = riddle("Gate I: The more you take, the more you leave behind. What are they?",
                         "1. Coins\n2. Footsteps\n3. Stones", '2', "Think of walking.");
    else
        success = riddle("Palace Gate: What runs but never walks?",
                         "1. A horse\n2. A soldier\n3. A river", '3', "It flows.");
    if (state == QUIT || state == DEMO_MENU || state == GAME_OVER) return;
    if (success) {
        if (first) player.gateOneUnlocked = 1;
        else player.palaceGateUnlocked = 1;
        importantMessage(first ? "Gate I unlocked!" : "Palace Gate unlocked!");
        changeRoom(first ? BATTLEFIELD_TWO : PALACE_COURTYARD, 2, 6);
    } else state = EXPLORATION;
}

/* Exactly two trusted witnesses and one rejected testimony. */
static int endingNumber(void)
{
    int i, trusted = 0;
    for (i = 0; i < 3; i++) {
        if (player.trust[i] < 0) return 0;
        trusted += player.trust[i] == 1;
    }
    if (trusted != 2) return 0;
    if (!player.trust[1]) return 1;
    if (!player.trust[0]) return 2;
    return 3;
}

static void endingScreen(void)
{
    int i, ending = endingNumber();
    char choice;
    for (i = 0; i < 3; i++) {
        if (player.trust[i] < 0) {
            importantMessage("Hear all three testimonies and decide whom to trust.");
            state = EXPLORATION;
            return;
        }
    }
    if (!ending) {
        importantMessage("Choose two testimonies to trust and one to distrust.");
        state = EXPLORATION;
        return;
    }

    puts("\n========== THE BACK DOOR ==========");
    displayTrust();
    puts("\nYour decision will determine Oni's fate.\n"
         "Y. Continue\nN. Return to courtyard");
    for (;;) {
        choice = readInput();
        if (state == QUIT || state == DEMO_MENU) return;
        if (choice == 'N') {
            state = EXPLORATION;
            return;
        }
        if (choice == 'Y') break;
        puts("Invalid choice.");
    }

    puts("\n=================================\n"
         "         THE FINAL CHAPTER\n"
         "=================================");
    switch (ending) {
        case 1:
            puts("\nENDING I - BLOODLUST\n");
            puts("Oni accepted the General's account and the Reverend's words, "
                 "but heard in them only what he wished to hear. He convinced "
                 "himself that his thirst for battle was a sacred calling. "
                 "The rage he had escaped returned, and he turned his blade "
                 "upon the palace and its refugees. By dawn, another place "
                 "of refuge had become a place of mourning.");
            break;
        case 2:
            puts("\nENDING II - THE FORGOTTEN\n");
            puts("The Woman's grief and the Reverend's testimony stayed with "
                 "Oni. Unable to reconcile his actions with the love and "
                 "faith he thought had guided him, he abandoned warfare and "
                 "vanished into the forest. Years passed, and travelers spoke "
                 "of a solitary figure among the trees. Some called him a "
                 "guardian, others a monster. In time, Oni became an urban legend.");
            break;
        case 3:
            puts("\nENDING III - THE FINAL SILENCE\n");
            puts("The General's account and the Woman's grief forced Oni to "
                 "confront the suffering his actions had caused. Overwhelmed "
                 "by despair, he lost sight of the possibility of living "
                 "differently. Tragically, Oni died by suicide. His death "
                 "did not undo the harm he had caused, and the survivors "
                 "were left to carry their grief. Other paths had been possible.");
            break;
    }
    puts("\n=================================\n"
         "          GAME COMPLETE\n"
         "=================================\n"
         "You have reached an ending.\n"
         "The full truth remains unknown.\n"
         "");
    puts(demoMode ? "1. Return to demo menu\n2. Quit" : "1. Return to main menu\n2. Quit");
    if (!demoMode) saveExists = 0;
    for (;;) {
        choice = readInput();
        if (state == QUIT || state == DEMO_MENU) return;
        if (choice == '1') { state = demoMode ? DEMO_MENU : MAIN_MENU; return; }
        if (choice == '2') { state = QUIT; return; }
        puts("Invalid choice.");
    }
}

/* Demo checkpoints are isolated from the regular session save.
 * Each numbered checkpoint starts with a clean, consistent player. */
static void demoMenu(void)
{
    char choice, ending;
    Path path = player.path;
    printf("\n========== DEMO SHORTCUTS ==========\n"
           "Character: %s\n", player.name);
    puts("1. Battlefield I - enemy\n"
         "2. Hidden Field - mysterious man\n"
         "3. Gate I - riddle\n"
         "4. Battlefield II - enemy\n"
         "5. Palace Gate - riddle\n"
         "6. Palace Courtyard - witnesses\n"
         "7. Inventory - ASCII items\n"
         "8. Back Door - ending preview\n"
         "9. Change character / difficulty\n"
         "P. Battlefield I - potion pickup\n"
         "L. Opening lore\n"
         "G/W/R. Jump beside a witness (keep courtyard decisions)\n"
         "C. Resume current demo map (encounters restart)\n"
         "0. Exit demo mode");
    choice = readInput();
    if (state == QUIT) return;
    if (choice == '0') { demoMode = 0; state = MAIN_MENU; return; }
    if (choice == '9') { state = CHARACTER_CREATION; return; }
    if (choice == 'C') {
        if (player.health <= 0) importantMessage("Select a fresh checkpoint after defeat.");
        else state = EXPLORATION;
        return;
    }
    if (choice == 'G' || choice == 'W' || choice == 'R') {
        if (player.room != PALACE_COURTYARD) {
            initializePlayer(path);
            player.enemyOneDefeated = player.enemyTwoDefeated = 1;
            player.gateOneUnlocked = player.palaceGateUnlocked = 1;
        }
        changeRoom(PALACE_COURTYARD,
                   choice == 'G' ? 5 : choice == 'W' ? 12 : 19, 2);
        return;
    }
    if (choice == '8') {
        puts("Select a demo trust pair:\n"
             "1. General + Reverend\n2. Woman + Reverend\n"
             "3. General + Woman\n0. Cancel");
        ending = readInput();
        if (state == QUIT || ending < '1' || ending > '3') return;
    } else if (!strchr("1234567PL", choice) || !choice) {
        puts("Invalid shortcut.");
        return;
    }
    initializePlayer(path);
    importantMessage("Demo checkpoint loaded (normal save unchanged).");
    switch (choice) {
        case '1': changeRoom(BATTLEFIELD_ONE, 17, 4); break;
        case 'P': changeRoom(BATTLEFIELD_ONE, 5, 4); break;
        case 'L': state = LORE; break;
        case '2': changeRoom(HIDDEN_FIELD, 13, 3); break;
        case '3':
            player.enemyOneDefeated = 1; player.potion = 1;
            changeRoom(BATTLEFIELD_ONE, 21, 4); break;
        case '4': case '5': case '6': case '8':
            player.enemyOneDefeated = player.gateOneUnlocked = 1;
            player.potion = 1;
            if (choice != '4') player.enemyTwoDefeated = 1;
            if (choice == '4' || choice == '5')
                changeRoom(BATTLEFIELD_TWO, choice == '4' ? 17 : 21, 4);
            else {
                player.palaceGateUnlocked = 1;
                changeRoom(PALACE_COURTYARD, choice == '6' ? 5 : 20,
                           choice == '6' ? 2 : 7);
                if (choice == '8') {
                    player.trust[0] = ending != '2';
                    player.trust[1] = ending != '1';
                    player.trust[2] = ending != '3';
                }
            }
            break;
        case '7':
            player.potion = player.sword = 1;
            if (path == CURSED) {
                player.shield = player.shieldAwarded = 1;
                player.shieldHits = 5;
            }
            changeRoom(HIDDEN_FIELD, 13, 3);
            state = INVENTORY;
            break;
    }
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    srand((unsigned)time(NULL));
    while (state != QUIT) {
        switch (state) {
            case MAIN_MENU: mainMenu(); break;
            case CHARACTER_CREATION: characterCreation(); break;
            case LORE: openingLore(); break;
            case EXPLORATION: exploration(); break;
            case INVENTORY: inventory(); break;
            case COMBAT: combat(); break;
            case PUZZLE: hiddenPuzzle(); break;
            case GATE_ONE: gatePuzzle(1); break;
            case PALACE_GATE: gatePuzzle(0); break;
            case DIALOGUE: witnessDialogue(); break;
            case ENDING: endingScreen(); break;
            case GAME_OVER:
                importantMessage("GAME OVER");
                state = demoMode ? DEMO_MENU : MAIN_MENU; break;
            case DEMO_MENU: demoMenu(); break;
            case QUIT: break;
        }
    }
    puts("\nThank you for playing Tale of ONI.");
    return 0;
}
