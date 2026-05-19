#include "practice_fixes.hpp"

#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/UILayer.hpp>

#include <algorithm>

void resetTPSBypassState();

namespace {
struct ScopedIgnoreRecordAction {
    Global& global;
    bool previous = false;

    explicit ScopedIgnoreRecordAction(Global& g)
        : global(g),
          previous(g.ignoreRecordAction) {
        global.ignoreRecordAction = true;
    }

    ~ScopedIgnoreRecordAction() {
        global.ignoreRecordAction = previous;
    }
};

struct PracticeCheckpointState {
    SupplementalPlayerState player1;
    SupplementalPlayerState player2;
    SupplementalPlayLayerState playLayer;
    std::vector<input> inputs;
    std::vector<gdr_legacy::FrameFix> frameFixes;
    int frame = 0;
    int rawFrame = 0;
    int previousFrame = 0;
    uintptr_t seed = 0;

    static PracticeCheckpointState capture(PlayLayer* playLayer) {
        PracticeCheckpointState state;
        if (!playLayer || !playLayer->m_player1) {
            return state;
        }

        auto& g = Global::get();
        state.playLayer = SupplementalPlayLayerState(playLayer);
        state.player1 = SupplementalPlayerState(playLayer->m_player1);
        if (playLayer->m_gameState.m_isDualMode && playLayer->m_player2) {
            state.player2 = SupplementalPlayerState(playLayer->m_player2);
        }

        state.inputs = g.macro.inputs;
        state.frameFixes = g.macro.frameFixes;
        state.frame = Global::getMacroFrame();
        state.rawFrame = g.m_frameCount;
        state.previousFrame = g.previousFrame;
        state.seed = GameToolbox::getfast_srand();
        return state;
    }

    void apply(PlayLayer* target) const {
        if (!target) {
            return;
        }

        playLayer.apply(target);
        if (target->m_player1) {
            player1.apply(target->m_player1);
        }
        if (target->m_gameState.m_isDualMode && target->m_player2) {
            player2.apply(target->m_player2);
        }
    }

    CheckpointData toGlobalCheckpointData() const {
        return CheckpointData{
            .frame = frame,
            .p1 = player1,
            .p2 = player2,
            .seed = seed,
            .previousFrame = previousFrame,
        };
    }
};

bool isActiveCheckpoint(PlayLayer* playLayer, CheckpointObject* checkpoint) {
    if (!playLayer || !checkpoint || !playLayer->m_checkpointArray) {
        return false;
    }

    for (unsigned int i = 0; i < playLayer->m_checkpointArray->count(); i++) {
        if (playLayer->m_checkpointArray->objectAtIndex(i) == checkpoint) {
            return true;
        }
    }

    return false;
}

void syncGlobalCheckpointData(
    const std::unordered_map<CheckpointObject*, PracticeCheckpointState>& checkpoints) {
    auto& globalCheckpoints = Global::get().checkpoints;
    globalCheckpoints.clear();

    for (auto const& [checkpoint, state] : checkpoints) {
        globalCheckpoints[checkpoint] = state.toGlobalCheckpointData();
    }
}

void pruneCheckpointStates(
    PlayLayer* playLayer,
    std::unordered_map<CheckpointObject*, PracticeCheckpointState>& checkpoints) {
    for (auto it = checkpoints.begin(); it != checkpoints.end();) {
        if (!isActiveCheckpoint(playLayer, it->first)) {
            it = checkpoints.erase(it);
        } else {
            ++it;
        }
    }

    syncGlobalCheckpointData(checkpoints);
}

void restoreMacroState(const PracticeCheckpointState& checkpoint) {
    auto& g = Global::get();
    bool wasRecording = g.state == state::recording;
    bool wasPlayingOrRecording = wasRecording || g.state == state::playing;

    if (!wasPlayingOrRecording) {
        return;
    }

    ScopedIgnoreRecordAction ignoreRecordAction(g);

    if (wasRecording) {
        g.macro.inputs = checkpoint.inputs;
        g.macro.frameFixes = checkpoint.frameFixes;
    }

    g.m_frameCount = checkpoint.rawFrame;
    g.previousFrame = checkpoint.previousFrame;
    GameToolbox::fast_srand(checkpoint.seed);

    int targetFrame = checkpoint.frame;
    if (wasRecording) {
        g.macro.inputs.erase(std::remove_if(g.macro.inputs.begin(),
                                            g.macro.inputs.end(),
                                            [targetFrame](const input& current) {
                                                return current.frame >= targetFrame;
                                            }),
                             g.macro.inputs.end());
        g.macro.frameFixes.erase(std::remove_if(g.macro.frameFixes.begin(),
                                                g.macro.frameFixes.end(),
                                                [targetFrame](const gdr_legacy::FrameFix& current) {
                                                    return current.frame >= targetFrame;
                                                }),
                                 g.macro.frameFixes.end());
    }

    Macro::syncPlaybackStateToFrame(targetFrame);
}
} // namespace

class $modify(FixPlayLayer, PlayLayer) {
    struct Fields {
        std::unordered_map<CheckpointObject*, PracticeCheckpointState> checkpoints;
    };

    void loadFromCheckpoint(CheckpointObject* checkpoint) {
        auto& g = Global::get();
        auto shouldFix = PracticeFix::shouldEnable();

        pruneCheckpointStates(this, m_fields->checkpoints);
        Macro::tryAutosave(m_level, checkpoint);

        if (shouldFix) {
            if (m_player1) {
                m_player1->m_isDashing = false;
            }
            if (m_gameState.m_isDualMode && m_player2) {
                m_player2->m_isDashing = false;
            }
        }

        PlayLayer::loadFromCheckpoint(checkpoint);
        resetTPSBypassState();
        pruneCheckpointStates(this, m_fields->checkpoints);

        auto saved = m_fields->checkpoints.find(checkpoint);
        if (saved == m_fields->checkpoints.end()) {
            return;
        }

        if (shouldFix) {
            saved->second.apply(this);
        }

        restoreMacroState(saved->second);
        g.checkpoints[checkpoint] = saved->second.toGlobalCheckpointData();
    }

    CheckpointObject* createCheckpoint() {
        auto* checkpoint = PlayLayer::createCheckpoint();
        if (!checkpoint) {
            return nullptr;
        }

        auto state = PracticeCheckpointState::capture(this);
        pruneCheckpointStates(this, m_fields->checkpoints);
        m_fields->checkpoints[checkpoint] = state;
        syncGlobalCheckpointData(m_fields->checkpoints);
        return checkpoint;
    }

    void removeCheckpoint(CheckpointObject* checkpoint) {
        m_fields->checkpoints.erase(checkpoint);
        Global::get().checkpoints.erase(checkpoint);
        PlayLayer::removeCheckpoint(checkpoint);
        pruneCheckpointStates(this, m_fields->checkpoints);
    }

    void resetLevel() {
        pruneCheckpointStates(this, m_fields->checkpoints);
        bool hadCheckpoints = m_checkpointArray && m_checkpointArray->count() > 0;
        if (!hadCheckpoints) {
            m_fields->checkpoints.clear();
            Global::get().checkpoints.clear();
        }

        PlayLayer::resetLevel();
        pruneCheckpointStates(this, m_fields->checkpoints);

        if (!m_checkpointArray || m_checkpointArray->count() <= 0) {
            m_fields->checkpoints.clear();
            Global::get().checkpoints.clear();
        }

        if (hadCheckpoints) {
            m_resumeTimer = 0;
            if (!m_queuedButtons.empty()) {
                m_queuedButtons.pop_back();
            }
        }
    }
};

class $modify(FixPlayerObject, PlayerObject) {
    void releaseAllButtons() {
        auto* playLayer = PlayLayer::get();
        if (!playLayer || !PracticeFix::shouldEnable()) {
            return PlayerObject::releaseAllButtons();
        }

        auto* gameLayer = GJBaseGameLayer::get();
        if (!gameLayer || !gameLayer->m_uiLayer) {
            return PlayerObject::releaseAllButtons();
        }

        if (this == gameLayer->m_player2 && !gameLayer->m_gameState.m_isDualMode) {
            return PlayerObject::releaseAllButtons();
        }

        bool isPlayer2 = this == gameLayer->m_player2;
        bool holding =
            isPlayer2
                ? (gameLayer->m_uiLayer->m_p2Jumping || gameLayer->m_uiLayer->m_p2TouchId != -1)
                : (gameLayer->m_uiLayer->m_p1Jumping || gameLayer->m_uiLayer->m_p1TouchId != -1);

        if (!holding) {
            PlayerObject::releaseAllButtons();
        }
    }
};

class $modify(FixUILayer, UILayer) {
    void handleKeypress(enumKeyCodes key, bool down, double timestamp) {
        auto* playLayer = PlayLayer::get();
        bool shouldPreserve = playLayer && PracticeFix::shouldEnable() && down &&
                              key == enumKeyCodes::KEY_R &&
                              playLayer->m_checkpointArray->count() > 0;

        bool p1Jumping = m_p1Jumping;
        bool p2Jumping = m_p2Jumping;
        int p1TouchId = m_p1TouchId;
        int p2TouchId = m_p2TouchId;

        UILayer::handleKeypress(key, down, timestamp);

        if (shouldPreserve) {
            m_p1Jumping = p1Jumping;
            m_p2Jumping = p2Jumping;
            m_p1TouchId = p1TouchId;
            m_p2TouchId = p2TouchId;
        }
    }
};
