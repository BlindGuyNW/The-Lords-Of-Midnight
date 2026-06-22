//
//  skeleton_main.cpp
//
//  Headless console front-end seed for the screen-reader build ("option 3").
//
//  Boots The Midnight Engine with NO Director and NO GLView, then runs an
//  interactive "look" loop: it announces who/where you are and lets you turn
//  and walk Luxor around Midnight using the same engine verbs and prose the
//  GUI uses (Character_LookLeft/Right, Character_Move, TME_GetCharacterText).
//  This proves the engine + graphics-free managers can drive a text/TTS client
//  without Axmol's render runtime, and is the first building block of Phase 2.
//
//  Built only when configured with -DSKELETON=ON (defines _SKELETON_); the
//  entry point is routed here from proj.win32/main.cpp.
//
//  Input: reads commands from stdin (one per line), so it works both
//  interactively in a terminal and via piped input, e.g.  echo r;f;q | exe
//

#if defined(_WIN32)
#  define WIN32_LEAN_AND_MEAN
#  define NOMINMAX
#  include <windows.h>
#  include <io.h>
#endif

#include "axmol.h"
#include "tme/tme_interface.h"
#include "system/storymanager.h"
#include "system/settingsmanager.h"

#include <cstdio>
#include <cstdarg>
#include <cctype>
#include <string>
#include <iostream>

namespace {

FILE* g_log = nullptr;

// Mirror output to stdout and a log file (a Win32 GUI-subsystem exe does not
// reliably deliver stdout to the launching console).
void out(const char* fmt, ...)
{
    va_list a;
    va_start(a, fmt); std::vprintf(fmt, a); va_end(a);
    if (g_log) { va_start(a, fmt); std::vfprintf(g_log, fmt, a); va_end(a); std::fflush(g_log); }
    std::fflush(stdout);
}

// Attach to the launching console so interactive typing works, while leaving
// any already-redirected/piped stream alone so `echo cmds | exe` still works.
bool isRedirected(DWORD stdHandle)
{
#if defined(_WIN32)
    DWORD t = GetFileType(GetStdHandle(stdHandle));
    return t == FILE_TYPE_PIPE || t == FILE_TYPE_DISK;   // a pipe or file, not a console
#else
    return false;
#endif
}

void setupConsoleIO()
{
#if defined(_WIN32)
    // Decide redirection BEFORE grabbing a console (attaching can reset the std
    // handles). Redirected streams are left untouched so `echo cmds | exe` and
    // stdout capture keep working; unredirected ones are bound to a console so
    // interactive typing works.
    const bool inRedir  = isRedirected(STD_INPUT_HANDLE);
    const bool outRedir = isRedirected(STD_OUTPUT_HANDLE);
    const bool errRedir = isRedirected(STD_ERROR_HANDLE);

    if (!inRedir || !outRedir || !errRedir) {
        if (!AttachConsole(ATTACH_PARENT_PROCESS))
            AllocConsole();
    }
    if (!outRedir) std::freopen("CONOUT$", "w", stdout);
    if (!errRedir) std::freopen("CONOUT$", "w", stderr);
    if (!inRedir)  std::freopen("CONIN$",  "r", stdin);

    std::ios::sync_with_stdio(true);
    std::cin.clear();
#endif
}

void describeLocation()
{
    character& c = TME_RefreshCurrentCharacter();
    out("%s\n", TME_GetCharacterText(c, "CharLocation").c_str());
}

void printHelp()
{
    out("\nCommands:  l = look left    r = look right    f = move forward\n");
    out(  "           i = repeat      h = help          q = quit\n\n");
}

} // namespace

int skeleton_main()
{
    USING_NS_TME;

    setupConsoleIO();
    g_log = std::fopen("skeleton_out.txt", "w");

    auto fu = ax::FileUtils::getInstance();
    const std::string root = fu->getDefaultResourceRootPath();

    if (!TME_Init(mxscenarioid::DEFAULT, RF_DEFAULT, DF_NORMAL)) {
        out("[skeleton] TME_Init FAILED - LOM database not found under %s\n", root.c_str());
        if (g_log) std::fclose(g_log);
        return 1;
    }

    character& c = TME_CurrentCharacter();
    out("====================================================\n");
    out(" Scenario : %s\n", TME_ScenarioName().c_str());
    out(" You are  : %s\n", c.longname.c_str());
    out("====================================================\n\n");
    describeLocation();
    printHelp();

    std::string line;
    bool running = true;
    while (running) {
        out("> ");
        if (!std::getline(std::cin, line))
            break;  // EOF (e.g. piped input exhausted)

        // first non-space character is the command
        char cmd = 0;
        for (unsigned char ch : line) {
            if (!std::isspace(ch)) { cmd = (char)std::tolower(ch); break; }
        }

        character& cur = TME_CurrentCharacter();
        switch (cmd) {
            case 'l': Character_LookLeft(cur);  out("\n"); describeLocation(); break;
            case 'r': Character_LookRight(cur); out("\n"); describeLocation(); break;
            case 'f':
                if (Character_Move(cur)) { out("\n"); describeLocation(); }
                else                     { out("You cannot move that way.\n"); }
                break;
            case 'i': case 0:  out("\n"); describeLocation(); break;
            case 'h': case '?': printHelp(); break;
            case 'q': running = false; break;
            default:  out("Unknown command '%c'. Press h for help.\n", cmd); break;
        }
    }

    out("\n[skeleton] farewell.\n");
    TME_DeInit();
    if (g_log) std::fclose(g_log);
    return 0;
}
