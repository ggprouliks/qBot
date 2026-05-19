#include "includes.hpp"

#include "practice_fixes/practice_fixes.hpp"
#include "ui/record_layer.hpp"

#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/UILayer.hpp>

$execute {
    geode::listenForSettingChanges<std::string>(
        "macro_accuracy",
        +[](std::string value) {
            auto& g = Global::get();
            g.frameFixes = false;
            g.inputFixes = false;
            if (value == "Frame Fixes")
                g.frameFixes = true;
            if (value == "Input Fixes")
                g.inputFixes = true;
        },
        Mod::get());

    geode::listenForSettingChanges<int64_t>(
        "frame_fixes_limit",
        +[](int64_t value) {
            Global::get().frameFixesLimit = value;
        },
        Mod::get());

    geode::listenForSettingChanges<bool>(
        "lock_delta",
        +[](bool value) {
            Global::get().lockDelta = value;
        },
        Mod::get());

    geode::listenForSettingChanges<bool>(
        "ssb_fix",
        +[](bool value) {
            Global::get().scrollSpeedBugFix = value;
        },
        Mod::get());

    geode::listenForSettingChanges<bool>(
        "auto_stop_playing",
        +[](bool value) {
            Global::get().stopPlaying = value;
        },
        Mod::get());
};

class $modify(EclipseSyncGJBGLHook, GJBaseGameLayer) {
    void update(float dt) {
        GJBaseGameLayer::update(dt);

        static bool hasEclipse = Loader::get()->getLoadedMod("eclipse.eclipse-menu") != nullptr;
        if (!hasEclipse)
            return;

        auto& g = Global::get();
        if (!g.tpsEnabled)
            return;

        bool eclipseEnabled = eclipse::config::getInternal("global.tpsbypass.toggle", false);
        double eclipseTps = eclipse::config::getInternal("global.tpsbypass", 240.0);

        if (!eclipseEnabled) {
            eclipse::config::setInternal("global.tpsbypass.toggle", true);
        }

        if (eclipseTps != static_cast<double>(g.tps)) {
            eclipse::config::setInternal("global.tpsbypass", static_cast<double>(g.tps));
        }
    }
};

class $modify(PlayLayer) {

    struct Fields {
        int delayedLevelRestart = -1;
    };

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        auto& g = Global::get();
        if (m_fields->delayedLevelRestart != -1 &&
            m_fields->delayedLevelRestart <= Global::getRawFrame()) {
            m_fields->delayedLevelRestart = -1;
            resetLevelFromStart();
        }
    }

    void onQuit() {
        if (Mod::get()->getSettingValue<bool>("disable_speedhack") &&
            Global::get().speedhackEnabled) {
            Global::toggleSpeedhack();
            Global::get().m_frameCount = 0;
        }
        PlayLayer::onQuit();
    }

    void pauseGame(bool b1) {
        auto& g = Global::get();

        if (!m_player1 || !m_player2)
            return PlayLayer::pauseGame(b1);
        if (g.state != state::recording)
            return PlayLayer::pauseGame(b1);

        g.ignoreRecordAction = true;
        PlayLayer::pauseGame(b1);
        g.ignoreRecordAction = false;
    }

    bool init(GJGameLevel* level, bool b1, bool b2) {
        auto& g = Global::get();
        g.firstAttempt = true;
        if (!PlayLayer::init(level, b1, b2))
            return false;
        g.currentSession = asp::time::SystemTime::now().timeSinceEpoch().millis();
        g.lastAutoSaveFrame = 0;
        return true;
    }

    void resetLevel() {
        bool hadCheckpoints = m_checkpointArray->count() > 0;

        auto& g = Global::get();
        bool previousIgnore = g.ignoreRecordAction;
        g.ignoreRecordAction = true;

        PlayLayer::resetLevel();

        g.ignoreRecordAction = previousIgnore;

        if (!hadCheckpoints)
            g.m_frameCount = 0;

        int rawFrame = Global::getRawFrame();
        int frame = Global::getMacroFrame();
        if (g.restart && m_isPlatformer && g.state != state::none)
            m_fields->delayedLevelRestart = rawFrame + 2;

        Global::updateSeed(true);

        g.safeMode = false;
        if (g.layoutMode)
            g.safeMode = true;

        g.currentAction = 0;
        g.currentFrameFix = 0;
        g.restart = false;
        g.respawnFrame = frame;

        if (g.state == state::playing && frame > 0)
            Macro::syncPlaybackStateToFrame(frame);

        if (g.state == state::recording)
            Macro::updateInfo(this);

        if ((!m_isPracticeMode || frame <= 1 ||
             (g.checkpoints.empty() && m_checkpointArray->count() <= 0)) &&
            g.state == state::recording) {
            g.macro.inputs.clear();
            g.macro.frameFixes.clear();
            g.checkpoints.clear();

            g.macro.framerate = 240.0;
            if (g.layer)
                static_cast<RecordLayer*>(g.layer)->updateTPS();
        }
    }
};

class $modify(BGLHook, GJBaseGameLayer) {

    struct Fields {
        bool macroInput = false;
    };

#ifndef GEODE_IS_MACOS
    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        auto& g = Global::get();
        PlayLayer* pl = PlayLayer::get();

        if (!pl)
            return GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);

        Global::updateSeed();

        bool rendering = false;
#ifndef GEODE_IS_IOS
        rendering = g.renderer.recording;
#endif

        if (g.state != state::none || rendering) {
            int frame = Global::getMacroFrame();
            if (frame > 2 && g.firstAttempt && g.macro.xdBotMacro) {
                g.firstAttempt = false;
                if ((m_isPlatformer || rendering) && !m_levelEndAnimationStarted)
                    return pl->resetLevelFromStart();
                else if (!m_levelEndAnimationStarted)
                    return pl->resetLevel();
            }

            if (g.previousFrame == frame && frame != 0 && g.macro.xdBotMacro)
                return GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
        }

        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);

        if (g.state == state::none)
            return;

        int frame = Global::getMacroFrame();
        g.previousFrame = frame;

        if (g.macro.xdBotMacro && g.restart && !m_levelEndAnimationStarted) {
#ifndef GEODE_IS_MOBILE
            if ((m_isPlatformer && g.state != state::none))
                return pl->resetLevelFromStart();
            else
                return pl->resetLevel();
#else
            if (m_isPlatformer && g.state != state::none)
                return pl->resetLevelFromStart();
            else
                return pl->resetLevel();
#endif
        }

        if (g.state == state::recording)
            handleRecording(frame);
        if (g.state == state::playing)
            handlePlaying(Global::getMacroFrame());
    }
#else
    void processQueuedButtons(float dt, bool clearInputQueue) {
        auto& g = Global::get();
        PlayLayer* pl = PlayLayer::get();

        if (!pl)
            return GJBaseGameLayer::processQueuedButtons(dt, clearInputQueue);

        Global::updateSeed();

        bool rendering = false;

        if (g.state != state::none || rendering) {
            int frame = Global::getMacroFrame();
            if (frame > 2 && g.firstAttempt && g.macro.xdBotMacro) {
                g.firstAttempt = false;
                if ((m_isPlatformer || rendering) && !m_levelEndAnimationStarted)
                    return pl->resetLevelFromStart();
                else if (!m_levelEndAnimationStarted)
                    return pl->resetLevel();
            }

            if (g.previousFrame == frame && frame != 0 && g.macro.xdBotMacro)
                return GJBaseGameLayer::processQueuedButtons(dt, clearInputQueue);
        }

        GJBaseGameLayer::processQueuedButtons(dt, clearInputQueue);

        if (g.state == state::none)
            return;

        int frame = Global::getMacroFrame();
        g.previousFrame = frame;

        if (g.macro.xdBotMacro && g.restart && !m_levelEndAnimationStarted) {
            if ((m_isPlatformer && g.state != state::none))
                return pl->resetLevelFromStart();
            else
                return pl->resetLevel();
        }

        if (g.state == state::recording)
            handleRecording(frame);
        if (g.state == state::playing)
            handlePlaying(Global::getMacroFrame());
    }
#endif

    void handleRecording(int frame) {
        auto& g = Global::get();

        if (!g.frameFixes || g.macro.inputs.empty())
            return;

        if (!g.macro.frameFixes.empty())
            if (1.f / Global::getTPS() * (frame - g.macro.frameFixes.back().frame) <
                1.f / g.frameFixesLimit)
                return;

        g.macro.recordFrameFix(frame, m_player1, m_player2);
    }

    bool isHoldActivatedRingMode(PlayerObject* player) {
        if (!player)
            return false;
        return player->m_isShip || player->m_isBird || player->m_isDart || player->m_isSwing;
    }

    void handlePlaying(int frame) {
        auto& g = Global::get();
        if (m_levelEndAnimationStarted)
            return;

        if (m_player1->m_isDead) {
            m_player1->releaseAllButtons();
            m_player2->releaseAllButtons();
            return;
        }

        m_fields->macroInput = true;

        while (g.currentAction < g.macro.inputs.size() &&
               frame >= g.macro.inputs[g.currentAction].frame) {
            auto input = g.macro.inputs[g.currentAction];
            if (frame != g.respawnFrame) {
                bool inputPlayer2 = input.player2;
                if (Macro::flipControls())
                    inputPlayer2 = !inputPlayer2;
                if (input.button != 0)
                    GJBaseGameLayer::handleButton(input.down, input.button, inputPlayer2);
                if (g.inputFixes) {
                    PlayerObject* player = inputPlayer2 && m_gameState.m_isDualMode && m_player2
                                               ? m_player2
                                               : m_player1;
                    Macro::applyPhysicsInput(player, input);
                }
            }
            g.currentAction++;
            g.safeMode = true;
        }

        g.respawnFrame = -1;
        m_fields->macroInput = false;

        if (g.currentAction == g.macro.inputs.size()) {
            if (g.stopPlaying) {
                Macro::togglePlaying();
                Macro::resetState(true);
                return;
            }
        }

        if (!(g.frameFixes || g.inputFixes) || !PlayLayer::get())
            return;

        while (g.currentFrameFix < g.macro.frameFixes.size() &&
               frame >= g.macro.frameFixes[g.currentFrameFix].frame) {
            auto& fix = g.macro.frameFixes[g.currentFrameFix];

            PlayerObject* p1 = m_player1;
            PlayerObject* p2 = m_player2;

            p1->setPosition(fix.p1.pos);
            if (fix.p1.rotate && fix.p1.rotation != 0.f)
                p1->setRotation(fix.p1.rotation);

            if (m_gameState.m_isDualMode) {
                p2->setPosition(fix.p2.pos);
                if (fix.p2.rotate && fix.p2.rotation != 0.f)
                    p2->setRotation(fix.p2.rotation);
            }

            g.currentFrameFix++;
        }
    }

    void handleButton(bool hold, int button, bool player2) {
        auto& g = Global::get();

        if (g.p2mirror && m_gameState.m_isDualMode && !g.autoclicker) {
            GJBaseGameLayer::handleButton(
                g.mod->getSavedValue<bool>("p2_input_mirror_inverted") ? !hold : hold,
                button,
                !player2);
        }

        if (g.state == state::none)
            return GJBaseGameLayer::handleButton(hold, button, player2);

        if (g.state == state::playing) {
            if (g.mod->getSavedValue<bool>("macro_ignore_inputs") && !m_fields->macroInput)
                return;

            return GJBaseGameLayer::handleButton(hold, button, player2);
        }

        int frame = Global::getMacroFrame();

        if (frame >= 10 && hold)
            Global::hasIncompatibleMods();

        if (g.state != state::recording)
            return GJBaseGameLayer::handleButton(hold, button, player2);

        if (g.inputFixes)
            g.macro.recordFrameFix(frame, m_player1, m_player2);

        GJBaseGameLayer::handleButton(hold, button, player2);

        if (!m_levelSettings->m_twoPlayerMode)
            player2 = false;

        if (!g.ignoreRecordAction && !g.creatingTrajectory && !m_player1->m_isDead) {
            g.macro.recordAction(frame, button, player2, hold);

            if (g.p2mirror && m_gameState.m_isDualMode)
                g.macro.recordAction(frame,
                                     button,
                                     !player2,
                                     g.mod->getSavedValue<bool>("p2_input_mirror_inverted") ? !hold
                                                                                            : hold);
        }
    }
};

class $modify(PauseLayer) {

    void onPracticeMode(CCObject* sender) {
        PauseLayer::onPracticeMode(sender);
        if (Global::get().state != state::none)
            PlayLayer::get()->resetLevel();
    }

    void onNormalMode(CCObject* sender) {
        PauseLayer::onNormalMode(sender);
        auto& g = Global::get();
        g.checkpoints.clear();
        if (g.restart) {
            if (PlayLayer* pl = PlayLayer::get())
                pl->resetLevel();
        }
    }

    void onQuit(CCObject* sender) {
        PauseLayer::onQuit(sender);
        Macro::resetState();
        Loader::get()->queueInMainThread([] {
            auto& g = Global::get();
#ifndef GEODE_IS_IOS
            if (g.renderer.recording)
                g.renderer.stop();
#endif
        });
    }

    void goEdit() {
        PauseLayer::goEdit();
        Macro::resetState();
        Loader::get()->queueInMainThread([] {
            auto& g = Global::get();
#ifndef GEODE_IS_IOS
            if (g.renderer.recording)
                g.renderer.stop();
#endif
        });
    }
};

class $modify(PlayerObject) {
    void removePendingCheckpoint() {
        auto& g = Global::get();
        auto* pl = PlayLayer::get();
        if (pl && g.state != state::none)
            return;

        PlayerObject::removePendingCheckpoint();
    }
};

class $modify(UILayer) {
    void onCheck(CCObject* sender) {
        auto* pl = PlayLayer::get();
        auto& g = Global::get();
        if (!pl || g.state == state::none || !pl->m_isPracticeMode || !pl->m_player1 ||
            pl->m_player1->m_isDead ||
            (pl->m_gameState.m_isDualMode && pl->m_player2 && pl->m_player2->m_isDead)) {
            return UILayer::onCheck(sender);
        }

        pl->markCheckpoint();
        pl->m_player1->removePendingCheckpoint();
    }
};

class $modify(MobileSwiftClick, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
#ifdef GEODE_IS_MOBILE
        m_allowedButtons.clear();
#endif
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }
};
