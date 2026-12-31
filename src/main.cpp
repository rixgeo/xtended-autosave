/*
    XtendedAutosave - GTA: San Andreas ASI mod
    Autosaves the game after a mission is passed.

    Author: rixgeo

    Reads configuration from XtendedAutosave.ini located next to this .asi:
        [XtendedAutosave]
        Slot=1              ; save slot 1..8 used for the autosave
        Message=1           ; 1 = show on-screen message after saving, 0 = silent
        MessageText=~r~Xtended Autosave by RIXGEO. Turn this message off or edit it whenever you like. ~y~I put this exact
        text here purely to annoy you~w~, ~b~and it's working, isn't it?~w~   ; free text shown (up to 255 chars)
        RestoreHealth=0     ; 1 = restore health to full on autosave, 0 = leave as-is

    Mission detection: hooks CRunningScript::ShutdownThisScript. Script
    activity that only happens when a mission is passed (a stat increment
    at a specific call site, and access to the missions-passed script
    global $629) arms a pass flag; when a mission thread then ends, the
    game saves to the requested PC save slot once mission cleanup has
    settled, outside script processing (see DoAutosave). This
    catches the save moment inside script processing itself, including
    the final mission, unlike watching mission state from outside. The
    manual-save 6-hour clock advance does not occur (see DoAutosave). If
    Message=1, MessageText is shown in the game's help-message box once
    the Mission Passed message clears.

    Built with plugin-sdk (C:\plugin-sdk), Win32 (x86) Release only.
*/

#include "plugin.h"
#include "CCutsceneMgr.h"     // CCutsceneMgr::ms_running
#include "CFileMgr.h"         // CFileMgr::SetDirMyDocuments
#include "CGarages.h"         // CGarages::MessageIDString
#include "CGenericGameStorage.h" // CGenericGameStorage::GenericSave
#include "CHud.h"             // CHud::SetHelpMessage, CHud::m_BigMessage
#include "CRunningScript.h"   // CRunningScript::ShutdownThisScript
#include "CStats.h"           // CStats::IncrementStat
#include "CTheScripts.h"      // CTheScripts::ScriptSpace
#include "CWorld.h"           // CWorld::Players
#include "common.h"           // FindPlayerPed

#include <stdio.h>
#include <string.h>
#include <string>
#include <windows.h>

using namespace plugin;

class XtendedAutosave {
public:
    // Configuration (see LoadConfig).
    int m_slot = 1;              // 1..8 (user pick), stored as 1..8
    bool m_showMessage = true;   // show on-screen confirmation
    char m_messageText[256] = "~r~Xtended Autosave by RIXGEO. Turn this message off or edit it whenever you like. ~y~I put this exact text here purely to annoy you~w~, ~b~and it's working, isn't it?~w~";
    bool m_restoreHealth = false; // restore health to full on autosave

    bool m_configLoaded = false;       // config read once
    bool m_showMessagePending = false; // autosave done, message not yet shown
    int m_framesSinceSave = 0;         // frames since autosave (pending message)

    // Mission-pass detection state (see InstallHooksOnce).
    bool m_shouldSave = false;             // a pass trigger fired; save at mission thread end
    bool m_pendingSave = false;            // mission passed; save once cleanup settles
    bool m_hooksInstalled = false;         // detection hooks in place
    unsigned char m_shutdownOrig[5] = { 0 }; // original ShutdownThisScript prologue bytes
    static XtendedAutosave *s_instance;

    XtendedAutosave() {
        s_instance = this;
        // Hook per-frame script processing (config + hook install) and
        // game processing (showing the confirmation message once the
        // Mission Passed big message has vanished).
        Events::processScriptsEvent += [this] { OnProcessScripts(); };
        Events::gameProcessEvent += [this] { OnGameProcess(); };
    }

    //-------------------------------------------------------------------------
    // Configuration
    //-------------------------------------------------------------------------
    static std::string GetIniPath() {
        const char *pluginDir = paths::GetPluginDirPathA();
        if (pluginDir && *pluginDir) {
            std::string dirStr = pluginDir;
            // Ensure trailing backslash.
            if (!dirStr.empty() && dirStr.back() != '\\' && dirStr.back() != '/')
                dirStr += '\\';
            dirStr += "XtendedAutosave.ini";
            return dirStr;
        }
        // Fallback: current working directory.
        return "XtendedAutosave.ini";
    }

    void LoadConfig() {
        if (m_configLoaded)
            return;
        m_configLoaded = true;

        std::string ini = GetIniPath();

        // Slot: clamp to 1..8.
        int slot = (int)GetPrivateProfileIntA("XtendedAutosave", "Slot", 1, ini.c_str());
        if (slot < 1) slot = 1;
        if (slot > 8) slot = 8;
        m_slot = slot;

        // Message: 1 or 0.
        m_showMessage = (GetPrivateProfileIntA("XtendedAutosave", "Message", 1, ini.c_str()) != 0);

        // MessageText: free text, capped at 255 chars.
        GetPrivateProfileStringA("XtendedAutosave", "MessageText", "~r~Xtended Autosave by RIXGEO. Turn this message off or edit it whenever you like. ~y~I put this exact text here purely to annoy you~w~, ~b~and it's working, isn't it?~w~",
                                 m_messageText, sizeof(m_messageText), ini.c_str());
        m_messageText[sizeof(m_messageText) - 1] = '\0';

        // RestoreHealth: 1 or 0.
        m_restoreHealth = (GetPrivateProfileIntA("XtendedAutosave", "RestoreHealth", 0, ini.c_str()) != 0);
    }

    // Write a default ini next to the plugin if none exists (first run
    // convenience). Written as plain text (not via the profile API) so the
    // comments and layout are preserved exactly as authored.
    void EnsureDefaultIni() {
        std::string ini = GetIniPath();
        if (GetFileAttributesA(ini.c_str()) != INVALID_FILE_ATTRIBUTES)
            return; // already present

        const char *def =
            "; =====================================================================\r\n"
            "; XtendedAutosave configuration file\r\n"
            "; Made by Georgian aka RIXGEO <3\r\n"
            "; Lines starting with a semicolon (;) are comments and are ignored.\r\n"
            "; =====================================================================\r\n"
            "\r\n"
            "[XtendedAutosave]\r\n"
            "\r\n"
            "; ---------------------------------------------------------------------\r\n"
            "; Slot\r\n"
            "; Which save slot the autosave is written to.\r\n"
            "; Allowed values: 1 to 8\r\n"
            "; Example: Slot=3 places the autosave in slot 3.\r\n"
            "; ---------------------------------------------------------------------\r\n"
            "Slot=1\r\n"
            "\r\n"
            "; ---------------------------------------------------------------------\r\n"
            "; Message\r\n"
            "; Controls whether the message text box appears when the game autosaves.\r\n"
            "; 1 = show the message box\r\n"
            "; 0 = hide the message box\r\n"
            "; The text shown is whatever is set in MessageText below.\r\n"
            "; ---------------------------------------------------------------------\r\n"
            "Message=1\r\n"
            "\r\n"
            "; ---------------------------------------------------------------------\r\n"
            "; MessageText\r\n"
            "; The text displayed in the message box when an autosave completes.\r\n"
            "; You can write anything you like. Keep it on one line.\r\n"
            "; This setting only has an effect when Message=1.\r\n"
            "; Colored text is supported in MessageText using these codes:\r\n"
            ";   ~r~  Red        ~g~  Green      ~b~  Blue\r\n"
            ";   ~y~  Yellow     ~w~  White      ~p~  Pink\r\n"
            "; A color code applies to the text after it, until the next code.\r\n"
            "; ---------------------------------------------------------------------\r\n"
            "MessageText=~r~Xtended Autosave by RIXGEO. Turn this message off or edit it whenever you like. ~y~I put this exact text here purely to annoy you~w~, ~b~and it's working, isn't it?~w~\r\n"
            "\r\n"
            "; ---------------------------------------------------------------------\r\n"
            "; RestoreHealth\r\n"
            "; Controls whether the player's health is restored to full when the\r\n"
            "; game autosaves.\r\n"
            "; 1 = restore health to 100%\r\n"
            "; 0 = leave health unchanged\r\n"
            "; The restored health is included in the autosave.\r\n"
            "; ---------------------------------------------------------------------\r\n"
            "RestoreHealth=0\r\n";

        FILE *f = fopen(ini.c_str(), "wb");
        if (!f)
            return;
        fwrite(def, 1, strlen(def), f);
        fclose(f);
    }

    //-------------------------------------------------------------------------
    // Per-frame (first frame only does work): load config, install hooks.
    //-------------------------------------------------------------------------
    void OnProcessScripts() {
        if (!m_configLoaded) {
            EnsureDefaultIni();
            LoadConfig();
        }

        InstallHooksOnce();
    }

    //-------------------------------------------------------------------------
    // Mission-pass detection hooks (installed once, on the first frame):
    //
    //  - JMP hook at CRunningScript::ShutdownThisScript (0x465AA0): when a
    //    mission script thread ends, save if a pass trigger fired during
    //    the mission. The hook reverts to the original bytes while calling
    //    the original function (otherwise the call would re-enter the hook
    //    forever), then reinstalls itself.
    //  - Call redirect at 0x480D11 (a CStats::IncrementStat call site used
    //    by mission-pass handling): arms the pass flag, then calls the
    //    original IncrementStat.
    //  - Call redirect at 0x465FC3 (a GetPointerToScriptVariable call
    //    site): arms the pass flag when script global $629 (total missions
    //    passed) is accessed, then returns the variable pointer.
    //-------------------------------------------------------------------------
    void InstallHooksOnce() {
        if (m_hooksInstalled)
            return;
        m_hooksInstalled = true;

        patch::GetRaw(0x465AA0, m_shutdownOrig, sizeof(m_shutdownOrig));
        InstallShutdownHook();
        patch::RedirectCall(0x480D11, HookIncrementStat);
        patch::RedirectCall(0x465FC3, HookGetPointerToScriptVariable);
    }

    void InstallShutdownHook() {
        patch::RedirectJump(0x465AA0, HookShutdownThisScript);
    }

    void RevertShutdownHook() {
        patch::SetRaw(0x465AA0, m_shutdownOrig, sizeof(m_shutdownOrig));
    }

    // Runs inside script processing when any script thread terminates.
    void HandleShutdownThisScript(CRunningScript *scr) {
        RevertShutdownHook();
        scr->ShutdownThisScript();
        InstallShutdownHook();

        if (!scr->m_bIsMission)
            return;

        if (m_shouldSave) {
            m_shouldSave = false;
            scr->m_bIsActive = false;
            // Do not save here: this runs inside script processing, mid
            // instruction, and mission cleanup may not be done. Queue the
            // save; OnGameProcess runs it once cleanup has settled (see
            // MissionSettled), after CTheScripts::Process has returned.
            // Saving in the unsettled window can freeze script state
            // mid-cleanup (e.g. a handle to a ped being deleted), which
            // then crashes on load when that script resumes.
            m_pendingSave = true;
        }
    }

    void NotePassTriggerStat(unsigned short /*stat*/, float /*value*/) {
        m_shouldSave = true;
    }

    void NoteGlobalVarAccess(tScriptParam *var) {
        if (!var)
            return;
        int index = (int)(((char *)var - CTheScripts::ScriptSpace) / 4);
        if (index == 629)
            m_shouldSave = true;
    }

    // Hook trampolines. Each matches the game calling convention at its
    // hook site, forwards to the instance handler above, and calls the
    // original game function where one is required.
    static void __fastcall HookShutdownThisScript(CRunningScript *scr, void *) {
        if (s_instance)
            s_instance->HandleShutdownThisScript(scr);
    }

    static void __cdecl HookIncrementStat(unsigned short stat, float value) {
        if (s_instance)
            s_instance->NotePassTriggerStat(stat, value);
        CStats::IncrementStat(stat, value);
    }

    static tScriptParam *__thiscall HookGetPointerToScriptVariable(CRunningScript *scr, unsigned char variableType) {
        tScriptParam *var = scr->GetPointerToScriptVariable(variableType);
        if (s_instance)
            s_instance->NoteGlobalVarAccess(var);
        return var;
    }

    //-------------------------------------------------------------------------
    // Show the confirmation message once the Mission Passed big message
    // has vanished, using the game's built-in help-message box (top-left
    // black bar, white text). SetHelpMessage copies the text and the game
    // draws it for a few seconds on its own (quick=true), so this is a
    // single one-shot call -- no per-frame drawing.
    //-------------------------------------------------------------------------
    void OnGameProcess() {
        // Deferred autosave: script processing for this frame is finished,
        // so script state is between instructions. Wait until mission
        // cleanup has settled before snapshotting (see MissionSettled);
        // after a long timeout, save anyway rather than not at all.
        if (m_pendingSave) {
            ++m_framesSinceSave;

            if (m_framesSinceSave >= 1200 ||
                (m_framesSinceSave >= 60 && MissionSettled())) {
                m_pendingSave = false;
                DoAutosave(); // resets m_framesSinceSave for the message wait
            }
        }

        if (!m_showMessagePending)
            return;

        ++m_framesSinceSave;

        if (m_framesSinceSave >= 1200) {
            m_showMessagePending = false; // never cleared; drop the message
            return;
        }

        // Brief settle delay so the end-of-mission state (Mission Passed
        // text being put up, cutscene finishing) is in place before the
        // clear check below.
        if (m_framesSinceSave < 60)
            return;

        if (MissionSettled()) {
            m_showMessagePending = false;
            CHud::SetHelpMessage(m_messageText, true, false, false);
        }
    }

    //-------------------------------------------------------------------------
    // True when mission-end activity has settled -- no big message on
    // screen (Mission Passed/Failed included), no cutscene running, no
    // garage message up. Used both to time the autosave snapshot (after
    // cleanup, so no half-deleted handle state is frozen into the save)
    // and to time the help message (SetHelpMessage mirrors the cutscene/
    // garage checks, and the help box is hidden while Mission Passed is
    // up, so showing it then would burn its display time unseen).
    //-------------------------------------------------------------------------
    bool MissionSettled() {
        if (CCutsceneMgr::ms_running)
            return false;
        if (CGarages::MessageIDString[0] != '\0')
            return false;
        for (int i = 0; i < 7; ++i) {
            if (CHud::m_BigMessage[i][0] != '\0')
                return false;
        }
        return true;
    }

    //-------------------------------------------------------------------------
    // Perform the autosave to the configured PC slot.
    //
    // Deliberately uses the component path (MakeValidSaveName +
    // SetDirMyDocuments + GenericSave) instead of C_PcSave::SaveSlot.
    // SaveSlot's DoGameSpecificStuffBeforeSave has manual-save side
    // effects that must not run during gameplay: it advances the clock
    // 6 hours (CGameLogic::PassTime), refills health, cleans the wanted
    // level, tears down ropes/pickups and tidies memory mid-game -- the
    // in-game teardown/memory work is also a prime suspect for the rare
    // bricked-save/crash-after-autosave reports. Skipping it means: no
    // time skip, no side effects, and no PassTime NOP needed anymore.
    // GenericSave itself captures the full game state (clock included)
    // as usual. Called from OnGameProcess, after script processing for
    // the frame has finished -- never from inside the script VM.
    //-------------------------------------------------------------------------
    void DoAutosave() {
        int saveSlot = m_slot - 1; // user slot 1..8 -> PC save index 0..7

        // Optional (RestoreHealth=1): restore health to full before saving,
        // so both the live game and the save file are at full health --
        // the same refill a manual save performs.
        if (m_restoreHealth) {
            if (CPlayerPed *player = FindPlayerPed()) {
                int maxHealth = CWorld::Players[0].m_nMaxHealth;
                if (maxHealth > 200)
                    maxHealth = 200;
                player->m_fHealth = (float)maxHealth;
            }
        }

        CGenericGameStorage::MakeValidSaveName(saveSlot);
        CFileMgr::SetDirMyDocuments();
        bool ok = CGenericGameStorage::GenericSave(0);

        if (ok && m_showMessage) {
            // Queue the confirmation message; OnGameProcess shows it once
            // the Mission Passed big message has vanished.
            m_showMessagePending = true;
            m_framesSinceSave = 0;
        }
    }
};

XtendedAutosave *XtendedAutosave::s_instance = nullptr;

// Global plugin instance: registers the event hooks when the .asi loads.
XtendedAutosave xtendedAutosave;
