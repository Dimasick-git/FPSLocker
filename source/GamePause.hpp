/********************************************************************************
 * File: GamePause.hpp
 * Author: Dimasick-git (RCU)
 * Description:
 *   Pause the running game through the Atmosphère cheat service (dmnt:cht): the
 *   whole game stops, sound included, with or without the NX-FPS plugin. The
 *   pause is lifted when the overlay hides or closes, so a game is never left
 *   frozen behind it.
 ********************************************************************************/
#pragma once
#include <tesla.hpp>

namespace GamePause {

    // dmnt:cht commands (Atmosphère stratosphere/dmnt, dmnt_cheat_service.hpp).
    enum Command : u32 {
        HasCheatProcess        = 65000,
        ForceOpenCheatProcess  = 65003,
        PauseCheatProcess      = 65004,
        ResumeCheatProcess     = 65005,
        ForceCloseCheatProcess = 65006,
    };

    inline Service g_service{};
    inline bool g_paused = false;
    inline bool g_opened = false;   // dmnt opened the game for us: close it again when the pause is lifted

    inline bool active() { return g_paused; }

    inline bool gameRunning() {
        u64 pid = 0;
        return R_SUCCEEDED(pmdmntGetApplicationProcessId(&pid)) && pid != 0;
    }

    inline bool pause() {
        if (g_paused) return true;
        Result rc = 0;
        tsl::hlp::doWithSmSession([&rc] { rc = smGetService(&g_service, "dmnt:cht"); });
        if (R_FAILED(rc)) return false;
        // Cheats may already hold the game open: then leave it open on resume.
        u8 has = 0;
        if (R_FAILED(serviceDispatchOut(&g_service, HasCheatProcess, has)) || !(has & 1)) {
            if (R_FAILED(serviceDispatch(&g_service, ForceOpenCheatProcess))) {
                serviceClose(&g_service);
                return false;
            }
            g_opened = true;
        }
        if (R_FAILED(serviceDispatch(&g_service, PauseCheatProcess))) {
            if (g_opened) serviceDispatch(&g_service, ForceCloseCheatProcess);
            g_opened = false;
            serviceClose(&g_service);
            return false;
        }
        g_paused = true;
        return true;
    }

    inline void resume() {
        if (!g_paused) return;
        serviceDispatch(&g_service, ResumeCheatProcess);
        if (g_opened) serviceDispatch(&g_service, ForceCloseCheatProcess);
        g_opened = false;
        serviceClose(&g_service);
        g_paused = false;
    }

    // Pause toggle for a menu; nullptr when no game is running.
    inline tsl::elm::CompactToggleListItem* addItem(tsl::elm::List* list, const std::string& label) {
        if (!gameRunning()) return nullptr;
        auto* item = new tsl::elm::CompactToggleListItem(label, active());
        item->setStateChangedListener([item](bool on) {
            if (!on) resume();
            else if (!pause()) item->setState(false);
        });
        list->addItem(item);
        return item;
    }

    // The pause was lifted elsewhere (the overlay hid): show it on the toggle.
    inline void sync(tsl::elm::CompactToggleListItem* item) {
        if (item && item->getState() != active()) item->setState(active());
    }
}
