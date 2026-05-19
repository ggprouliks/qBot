#include "show_trajectory.hpp"

#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/GameObject.hpp>
#include <Geode/modify/EffectGameObject.hpp>
#include <Geode/modify/RingObject.hpp>
#include <Geode/modify/HardStreak.hpp>

ShowTrajectory& t = ShowTrajectory::get();

namespace {
bool shouldSimulateObject(GameObject* obj) {
    return obj && objectTypes.contains(static_cast<int>(obj->m_objectType));
}

void snapshotObjectStates(PlayLayer* pl) {
    t.objSnapshot.clear();
    if (!pl || !pl->m_objects)
        return;

    t.objSnapshot.reserve(pl->m_objects->count() / 4);
    for (auto* obj : pl->m_objects->asExt<GameObject>()) {
        if (!obj || !shouldSimulateObject(obj))
            continue;

        auto* effect = typeinfo_cast<EffectGameObject*>(obj);
        auto* ring = typeinfo_cast<RingObject*>(obj);
        auto* enhanced = typeinfo_cast<EnhancedGameObject*>(obj);

        t.objSnapshot.push_back({
            effect,
            ring,
            obj->m_isActivated,
            enhanced ? enhanced->m_activated : false,
            enhanced ? enhanced->m_activatedByPlayer1 : false,
            enhanced ? enhanced->m_activatedByPlayer2 : false,
            ring ? ring->m_claimTouch : false,
        });
    }
}

void restoreObjectStates() {
    for (const auto& snapshot : t.objSnapshot) {
        if (!snapshot.obj)
            continue;

        snapshot.obj->m_isActivated = snapshot.isActivated;
        if (auto* enhanced = typeinfo_cast<EnhancedGameObject*>(snapshot.obj)) {
            enhanced->m_activated = snapshot.activated;
            enhanced->m_activatedByPlayer1 = snapshot.activatedByP1;
            enhanced->m_activatedByPlayer2 = snapshot.activatedByP2;
        }
        if (snapshot.ring)
            snapshot.ring->m_claimTouch = snapshot.claimTouch;
    }
    t.objSnapshot.clear();
}
} // namespace

$execute {

    t.color1 = ccc4FFromccc3B(Mod::get()->getSavedValue<cocos2d::ccColor3B>("trajectory_color1"));
    t.color2 = ccc4FFromccc3B(Mod::get()->getSavedValue<cocos2d::ccColor3B>("trajectory_color2"));
    t.length = geode::utils::numFromString<int>(
                   Mod::get()->getSavedValue<std::string>("trajectory_length"))
                   .unwrapOr(0);
    t.updateMergedColor();
};

void ShowTrajectory::trajectoryOff() {
    if (t.trajectoryNode()) {
        t.trajectoryNode()->clear();
        t.trajectoryNode()->setVisible(false);
    }
}

void ShowTrajectory::updateTrajectory(PlayLayer* pl) {
    if (!t.fakePlayer1 || !t.fakePlayer2)
        return;

    auto& g = Global::get();

    g.safeMode = true;

    t.creatingTrajectory = true;
    g.creatingTrajectory = true;

    t.trajectoryNode()->setVisible(true);
    t.trajectoryNode()->clear();
    t.delta = 60.f / std::max(Global::getTPS(), 240.f);

    if (t.fakePlayer1 && pl->m_player1) {
        createTrajectory(pl, t.fakePlayer1, pl->m_player1, true);
        createTrajectory(pl, t.fakePlayer2, pl->m_player1, false);

        if (g.trajectoryBothSides) {
            createTrajectory(pl, t.fakePlayer1, pl->m_player1, true, true);
            createTrajectory(pl, t.fakePlayer2, pl->m_player1, false, true);
        }
    }

    if (pl->m_gameState.m_isDualMode && pl->m_player2) {
        createTrajectory(pl, t.fakePlayer2, pl->m_player2, true);
        createTrajectory(pl, t.fakePlayer1, pl->m_player2, false);

        if (g.trajectoryBothSides) {
            createTrajectory(pl, t.fakePlayer2, pl->m_player2, true, true);
            createTrajectory(pl, t.fakePlayer1, pl->m_player2, false, true);
        }
    }

    t.creatingTrajectory = false;
    g.creatingTrajectory = false;
}
float rot = 0.f;
void ShowTrajectory::createTrajectory(
    PlayLayer* pl, PlayerObject* fakePlayer, PlayerObject* realPlayer, bool hold, bool inverted) {

    bool player2 = pl->m_player2 == realPlayer;
    auto& g = Global::get();

    GJGameState gameState = pl->m_gameState;
    std::optional<EffectManagerState> effectState;
    if (pl->m_effectManager) {
        effectState.emplace();
        pl->m_effectManager->saveToState(*effectState);
    }
    snapshotObjectStates(pl);

    fakePlayer->copyAttributes(realPlayer);
    PlayerPracticeFixes::transfer(realPlayer, fakePlayer, true);
    fakePlayer->m_maybeReducedEffects = true;
    fakePlayer->m_playEffects = false;
    fakePlayer->setPosition(realPlayer->m_position);
    fakePlayer->setRotation(realPlayer->getRotation());

    t.cancelTrajectory = false;
    t.deathRotation = fakePlayer->getRotation();

    int steps = std::min<int>(
        480,
        std::max<int>(1,
                      std::ceil(t.length * (std::max(Global::getTPS(), 240.f) / 240.f) /
                                std::max(pl->m_gameState.m_timeWarp, 0.001f))));

    for (int i = 0; i < steps; i++) {
        CCPoint prevPos = fakePlayer->getPosition();

        if (hold) {
            if (player2)
                t.player2Trajectory[i] = prevPos;
            else
                t.player1Trajectory[i] = prevPos;
        }

        if (i == 0) {
            hold ? fakePlayer->pushButton(static_cast<PlayerButton>(1))
                 : fakePlayer->releaseButton(static_cast<PlayerButton>(1));
            if (pl->m_levelSettings->m_platformerMode)
                (inverted ? !realPlayer->m_isGoingLeft : realPlayer->m_isGoingLeft)
                    ? fakePlayer->pushButton(static_cast<PlayerButton>(2))
                    : fakePlayer->pushButton(static_cast<PlayerButton>(3));
        }

        if (g.state == state::playing) {
            size_t action = g.currentAction;
            int frame = Global::getMacroFrame() + i;
            while (action < g.macro.inputs.size() &&
                   g.macro.inputs[action].frame <= static_cast<uint64_t>(frame)) {
                const auto& inp = g.macro.inputs[action];
                PlayerObject* target = inp.player2 ? t.fakePlayer2 : t.fakePlayer1;
                if (target) {
                    inp.down ? target->pushButton(static_cast<PlayerButton>(inp.button))
                             : target->releaseButton(static_cast<PlayerButton>(inp.button));
                }
                action++;
            }
        }

        double physicsDt = 1.0 / std::max(Global::getTPS(), 240.f);
        pl->m_gameState.m_totalTime += physicsDt;
        pl->m_gameState.m_unkDouble3 += physicsDt / std::max(pl->m_gameState.m_timeWarp, 0.001f);
        pl->m_gameState.m_currentProgress++;
        pl->m_gameState.m_unkUint5 +=
            static_cast<int>(std::round(pl->m_gameState.m_timeWarp * 1000.0f));
        fakePlayer->m_totalTime += physicsDt;

        float playerSpeed = *reinterpret_cast<float*>(&pl->m_gameState.m_timeModRelated);
        if (playerSpeed != 0.0f) {
            pl->m_gameState.m_timeModRelated = 0;
            pl->m_gameState.m_timeModRelated2 = 0;
            fakePlayer->updateTimeMod(playerSpeed, true);
        }

        fakePlayer->update(t.delta);
        fakePlayer->m_unkUnused3 = fakePlayer->getRotation();
        fakePlayer->updateRotation(t.delta);
        fakePlayer->m_shipRotation = fakePlayer->getPosition();
        fakePlayer->updatePlayerScale();

        fakePlayer->m_collisionLogTop->removeAllObjects();
        fakePlayer->m_collisionLogBottom->removeAllObjects();
        fakePlayer->m_collisionLogLeft->removeAllObjects();
        fakePlayer->m_collisionLogRight->removeAllObjects();

        if (pl->checkCollisions(fakePlayer, t.delta, false) == 1)
            t.cancelTrajectory = true;
        if (pl->m_effectManager)
            pl->m_effectManager->postCollisionCheck();

        if (t.cancelTrajectory) {
            drawPlayerHitbox(fakePlayer, t.trajectoryNode());
            break;
        }

        cocos2d::ccColor4F color = hold ? t.color1 : t.color2;

        if (!hold) {
            if ((player2 && t.player2Trajectory[i] == prevPos) ||
                !player2 && t.player1Trajectory[i] == prevPos)
                color = t.color3;
        }

        if (i >= steps - 40)
            color.a = (steps - i) / 40.f;

        float width = 0.6f / std::max(pl->m_gameState.m_cameraZoom, 0.001f);
        t.trajectoryNode()->drawSegment(prevPos, fakePlayer->getPosition(), width, color);
    }

    pl->m_gameState = gameState;
    if (effectState && pl->m_effectManager)
        pl->m_effectManager->loadFromState(*effectState);
    restoreObjectStates();
    fakePlayer->setVisible(false);
}

void ShowTrajectory::drawPlayerHitbox(PlayerObject* player, CCDrawNode* drawNode) {
    cocos2d::CCRect bigRect = player->GameObject::getObjectRect();
    cocos2d::CCRect smallRect = player->GameObject::getObjectRect(0.3, 0.3);

    std::vector<cocos2d::CCPoint> vertices =
        ShowTrajectory::getVertices(player, bigRect, t.deathRotation);
    drawNode->drawPolygon(
        &vertices[0], 4, ccc4f(t.color2.r, t.color2.g, t.color2.b, 0.2f), 0.5, t.color2);

    vertices = ShowTrajectory::getVertices(player, smallRect, t.deathRotation);
    drawNode->drawPolygon(&vertices[0],
                          4,
                          ccc4f(t.color3.r, t.color3.g, t.color3.b, 0.2f),
                          0.35,
                          ccc4f(t.color3.r, t.color3.g, t.color3.b, 0.55f));
}

std::vector<cocos2d::CCPoint>
ShowTrajectory::getVertices(PlayerObject* player, cocos2d::CCRect rect, float rotation) {
    std::vector<cocos2d::CCPoint> vertices = {ccp(rect.getMinX(), rect.getMaxY()),
                                              ccp(rect.getMaxX(), rect.getMaxY()),
                                              ccp(rect.getMaxX(), rect.getMinY()),
                                              ccp(rect.getMinX(), rect.getMinY())};

    cocos2d::CCPoint center =
        ccp((rect.getMinX() + rect.getMaxX()) / 2.f, (rect.getMinY() + rect.getMaxY()) / 2.f);

    float size = static_cast<int>(rect.getMaxX() - rect.getMinX());

    if ((size == 18 || size == 5) && player->getScale() == 1) {
        for (auto& vertex : vertices) {
            vertex.x = center.x + (vertex.x - center.x) / 0.6f;
            vertex.y = center.y + (vertex.y - center.y) / 0.6f;
        }
    }

    if ((size == 7 || size == 30 || size == 29 || size == 9) && player->getScale() != 1) {
        for (auto& vertex : vertices) {
            vertex.x = center.x + (vertex.x - center.x) * 0.6;
            vertex.y = center.y + (vertex.y - center.y) * 0.6f;
        }
    }

    if (player->m_isDart) {
        for (auto& vertex : vertices) {
            vertex.x = center.x + (vertex.x - center.x) * 0.3f;
            vertex.y = center.y + (vertex.y - center.y) * 0.3f;
        }
    }

    float angle = CC_DEGREES_TO_RADIANS(rotation * -1.f);
    for (auto& vertex : vertices) {
        float x = vertex.x - center.x;
        float y = vertex.y - center.y;

        float xNew = center.x + (x * cos(angle)) - (y * sin(angle));
        float yNew = center.y + (x * sin(angle)) + (y * cos(angle));

        vertex.x = xNew;
        vertex.y = yNew;
    }

    return vertices;
}

void ShowTrajectory::updateMergedColor() {
    cocos2d::ccColor4F newColor = {0.f, 0.f, 0.f, 1.f};

    newColor.r = (color1.r + color2.r) / 2;
    newColor.b = (color1.b + color2.b) / 2;
    newColor.g = (color1.g + color2.g) / 2;

    newColor.r = std::min(1.f, newColor.r + 0.45f);
    newColor.g = std::min(1.f, newColor.g + 0.45f);
    newColor.b = std::min(1.f, newColor.b + 0.45f);

    color3 = newColor;
}

void ShowTrajectory::handlePortal(PlayerObject* player, int id) {
    if (!portalIDs.contains(id))
        return;

    switch (id) {
    case 101:
        player->togglePlayerScale(true, true);
        player->updatePlayerScale();
        break;
    case 99:
        player->togglePlayerScale(false, true);
        player->updatePlayerScale();
        break;
        // case 11:
        // player->flipGravity(true, true); break;
        // case 10:
        // player->flipGravity(false, true); break;
    case 200:
        player->m_playerSpeed = 0.7f;
        break;
    case 201:
        player->m_playerSpeed = 0.9f;
        break;
    case 202:
        player->m_playerSpeed = 1.1f;
        break;
    case 203:
        player->m_playerSpeed = 1.3f;
        break;
    case 1334:
        player->m_playerSpeed = 1.6f;
        break;
    }
}

cocos2d::CCDrawNode* ShowTrajectory::trajectoryNode() {

    static TrajectoryNode* instance = nullptr;

    if (!instance) {
        instance = TrajectoryNode::create();
        instance->retain();

        cocos2d::_ccBlendFunc blendFunc;
        blendFunc.src = GL_SRC_ALPHA;
        blendFunc.dst = GL_ONE_MINUS_SRC_ALPHA;

        instance->setBlendFunc(blendFunc);
    }

    return instance;
}

class $modify(PlayLayer) {

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!t.trajectoryNode() || t.creatingTrajectory)
            return;

        if (Global::get().showTrajectory) {
            ShowTrajectory::updateTrajectory(this);
        }
    }

    void playGravityEffect(bool flip) {
        if (!t.creatingTrajectory)
            PlayLayer::playGravityEffect(flip);
    }

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();

        t.fakePlayer1 = nullptr;
        t.fakePlayer2 = nullptr;
        t.cancelTrajectory = false;
        t.creatingTrajectory = false;

        t.fakePlayer1 = PlayerObject::create(1, 1, this, this, true);
        t.fakePlayer1->retain();
        t.fakePlayer1->setPosition({0, 105});
        t.fakePlayer1->setVisible(false);
        m_objectLayer->addChild(t.fakePlayer1);

        t.fakePlayer2 = PlayerObject::create(1, 1, this, this, true);
        t.fakePlayer2->retain();
        t.fakePlayer2->setPosition({0, 105});
        t.fakePlayer2->setVisible(false);
        m_objectLayer->addChild(t.fakePlayer2);

        m_objectLayer->addChild(t.trajectoryNode(), 500);
    }

    void destroyPlayer(PlayerObject* player, GameObject* gameObject) {
        if (t.creatingTrajectory || (player == t.fakePlayer1 || player == t.fakePlayer2)) {
            t.deathRotation = player->getRotation();
            t.cancelTrajectory = true;
            return;
        }

        PlayLayer::destroyPlayer(player, gameObject);
    }

    void onQuit() {
        if (t.trajectoryNode())
            t.trajectoryNode()->clear();

        t.fakePlayer1 = nullptr;
        t.fakePlayer2 = nullptr;
        t.cancelTrajectory = false;
        t.creatingTrajectory = false;

        PlayLayer::onQuit();
    }

    void playEndAnimationToPos(cocos2d::CCPoint p0) {
        if (!t.creatingTrajectory)
            PlayLayer::playEndAnimationToPos(p0);
    }
};

class $modify(PauseLayer) {
    void goEdit() {
        if (t.trajectoryNode())
            t.trajectoryNode()->clear();

        t.fakePlayer1 = nullptr;
        t.fakePlayer2 = nullptr;
        t.cancelTrajectory = false;
        t.creatingTrajectory = false;

        PauseLayer::goEdit();
    }
};

class $modify(GJBaseGameLayer) {

    void
    collisionCheckObjects(PlayerObject* p0, gd::vector<GameObject*>* objects, int p2, float p3) {
        if (t.creatingTrajectory) {
            std::vector<GameObject*> disabledObjects;

            for (const auto& obj : *objects) {
                if (!obj)
                    continue;

                if ((!objectTypes.contains(static_cast<int>(obj->m_objectType)) &&
                     !portalIDs.contains(obj->m_objectID)) ||
                    collectibleIDs.contains(obj->m_objectID)) {
                    if (obj->m_isDisabled || obj->m_isDisabled2)
                        continue;

                    disabledObjects.push_back(obj);
                    obj->m_isDisabled = true;
                    obj->m_isDisabled2 = true;
                }
            }

            GJBaseGameLayer::collisionCheckObjects(p0, objects, p2, p3);

            for (const auto& obj : disabledObjects) {
                if (!obj)
                    continue;

                obj->m_isDisabled = false;
                obj->m_isDisabled2 = false;
            }

            disabledObjects.clear();

            return;
        }

        GJBaseGameLayer::collisionCheckObjects(p0, objects, p2, p3);
    }

    bool canBeActivatedByPlayer(PlayerObject* p0, EffectGameObject* p1) {
        if (t.creatingTrajectory) {
            if (!shouldSimulateObject(p1))
                return false;
        }

        return GJBaseGameLayer::canBeActivatedByPlayer(p0, p1);
    }

    void playerTouchedRing(PlayerObject* p0, RingObject* p1) {
        if (t.creatingTrajectory && p0 != t.fakePlayer1 && p0 != t.fakePlayer2)
            return;

        GJBaseGameLayer::playerTouchedRing(p0, p1);
    }

    void playerTouchedTrigger(PlayerObject* p0, EffectGameObject* p1) {
        if (t.creatingTrajectory) {
            if (!shouldSimulateObject(p1))
                return;
        }

        GJBaseGameLayer::playerTouchedTrigger(p0, p1);
    }

    void activateSFXTrigger(SFXTriggerGameObject* p0) {
        if (!t.creatingTrajectory)
            GJBaseGameLayer::activateSFXTrigger(p0);
    }
    void activateSFXEditTrigger(SFXTriggerGameObject* p0) {
        if (!t.creatingTrajectory)
            GJBaseGameLayer::activateSFXEditTrigger(p0);
    }
    void activateSongEditTrigger(SongTriggerGameObject* p0) {
        if (!t.creatingTrajectory)
            GJBaseGameLayer::activateSongEditTrigger(p0);
    }
    void activateSongTrigger(SongTriggerGameObject* p0) {
        if (!t.creatingTrajectory)
            GJBaseGameLayer::activateSongTrigger(p0);
    }

    void gameEventTriggered(GJGameEvent p0, int p1, int p2) {
        if (!t.creatingTrajectory)
            GJBaseGameLayer::gameEventTriggered(p0, p1, p2);
    }

    void lightningFlash(cocos2d::CCPoint p0,
                        cocos2d::CCPoint p1,
                        cocos2d::ccColor3B p2,
                        float p3,
                        float p4,
                        int p5,
                        bool p6,
                        float p7) {
        if (!t.creatingTrajectory)
            GJBaseGameLayer::lightningFlash(p0, p1, p2, p3, p4, p5, p6, p7);
    }

    void teleportPlayer(TeleportPortalObject* object, PlayerObject* player) {
        if (!t.creatingTrajectory) {
            GJBaseGameLayer::teleportPlayer(object, player);
            return;
        }

        if (!object) {
            GJBaseGameLayer::teleportPlayer(object, player);
            return;
        }

        bool hadNoEffects = object->m_hasNoEffects;
        object->m_hasNoEffects = true;
        GJBaseGameLayer::teleportPlayer(object, player);
        object->m_hasNoEffects = hadNoEffects;
    }

    void playExitDualEffect(PlayerObject* p0) {
        if (!t.creatingTrajectory)
            GJBaseGameLayer::playExitDualEffect(p0);
    }
};

class $modify(PlayerObject) {

    void update(float dt) {
        PlayerObject::update(dt);
        t.delta = dt;
    }

    void playSpiderDashEffect(cocos2d::CCPoint p0, cocos2d::CCPoint p1) {
        if (!t.creatingTrajectory)
            PlayerObject::playSpiderDashEffect(p0, p1);
    }

    void playSpawnEffect() {
        if (!t.creatingTrajectory)
            PlayerObject::playSpawnEffect();
    }

    void playDeathEffect() {
        if (!t.creatingTrajectory)
            PlayerObject::playDeathEffect();
    }

    void spawnCircle() {
        if (!t.creatingTrajectory)
            PlayerObject::spawnCircle();
    }

    void spawnDualCircle() {
        if (!t.creatingTrajectory)
            PlayerObject::spawnDualCircle();
    }

    void spawnPortalCircle(cocos2d::ccColor3B p0, float p1) {
        if (!t.creatingTrajectory)
            PlayerObject::spawnPortalCircle(p0, p1);
    }

    void spawnScaleCircle() {
        if (!t.creatingTrajectory)
            PlayerObject::spawnScaleCircle();
    }

    void incrementJumps() {
        if (!t.creatingTrajectory)
            PlayerObject::incrementJumps();
    }

    void ringJump(RingObject* p0, bool p1) {
        PlayerObject::ringJump(p0, p1);
    }
};

class $modify(RingObject) {
    void spawnCircle() {
        if (!t.creatingTrajectory)
            RingObject::spawnCircle();
    }
};

class $modify(HardStreak) {

    void addPoint(cocos2d::CCPoint p0) {
        if (!t.creatingTrajectory)
            HardStreak::addPoint(p0);
    }
};

class $modify(GameObject) {

    void playShineEffect() {
        if (!t.creatingTrajectory)
            GameObject::playShineEffect();
    }
};

class $modify(EffectGameObject) {
    void playTriggerEffect() {
        if (!t.creatingTrajectory)
            EffectGameObject::playTriggerEffect();
    }

    void triggerObject(GJBaseGameLayer* p0, int p1, const gd::vector<int>* p2) {
        if (t.creatingTrajectory && !shouldSimulateObject(this))
            return;

        EffectGameObject::triggerObject(p0, p1, p2);
    }
};
