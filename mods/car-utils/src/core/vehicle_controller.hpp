#pragma once
// Чистая кроссплатформенная логика управления ремнём, дверьми, двигателем и автозаправкой
// для sokolovds.car-utils (без WinAPI и потоков; покрыто tests/test_vehicle_controller.cpp).
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "rh_workshop_sdk.hpp"

namespace wscarutils {

inline constexpr const char* kCtrlAutoBelt = "auto_belt";
inline constexpr const char* kPrefAutoBelt = "auto_belt";
inline constexpr const char* kCtrlAutoLock = "auto_lock";
inline constexpr const char* kPrefAutoLock = "auto_lock";
inline constexpr const char* kCtrlAutoEngine = "auto_engine";
inline constexpr const char* kPrefAutoEngine = "auto_engine";
inline constexpr const char* kCtrlAutoLockPassenger = "auto_lock_passenger";
inline constexpr const char* kPrefAutoLockPassenger = "auto_lock_passenger";
inline constexpr const char* kCtrlAutoRefuel = "auto_refuel";
inline constexpr const char* kPrefAutoRefuel = "auto_refuel";
inline constexpr const char* kPrefLearnedFuels = "learned_fuels";

inline constexpr uint64_t kEntryDelayMs = 1000u;
inline constexpr uint64_t kActionGapMs = 1000u;
inline constexpr uint64_t kBeltRetryDelayMs = 1500u;
inline constexpr uint64_t kBeltCmdRetryDelayMs = 4000u;
inline constexpr uint32_t kMaxBeltAttempts = 3u;
inline constexpr float kMovingSpeedThresholdKmh = 0.5f;

inline constexpr uint64_t kRefuelRetryDelayMs = 600u;
inline constexpr uint64_t kFuelMismatchWindowMs = 8000u;
inline constexpr size_t kMaxLearnedFuels = 256u;

struct Config {
    bool autoBelt = true;
    bool autoLock = true;
    bool autoEngine = false;
    bool autoLockPassenger = false;
    bool autoRefuel = true;
};

struct RefuelCommand {
    bool trigger = false;
    uint32_t fuelType = WS_VEH_FUEL_UNKNOWN;
    uint32_t fillPercent = 100u;
};

struct ActionCommand {
    uint32_t vehicleAction = 0u;
    bool sendRemCommand = false;
};

inline bool IsBeltAndLockApplicable(uint32_t vehicleType)
{
    return vehicleType != WS_VEH_TYPE_BIKE && vehicleType != WS_VEH_TYPE_BMX;
}

inline bool IsPetrolFuel(uint32_t fuelType)
{
    return fuelType >= WS_VEH_FUEL_92 && fuelType <= WS_VEH_FUEL_DT;
}

inline std::string ToLowerUtf8(std::string_view text)
{
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size();) {
        const unsigned char b = static_cast<unsigned char>(text[i]);
        if (b < 0x80u) {
            out.push_back((b >= 'A' && b <= 'Z') ? static_cast<char>(b + ('a' - 'A')) : static_cast<char>(b));
            ++i;
        } else if ((b & 0xE0u) == 0xC0u && i + 1u < text.size()) {
            const unsigned char b1 = static_cast<unsigned char>(text[i + 1]);
            if ((b1 & 0xC0u) == 0x80u) {
                uint32_t cp = (static_cast<uint32_t>(b & 0x1Fu) << 6) | (b1 & 0x3Fu);
                if (cp >= 0x0410u && cp <= 0x042Fu) {
                    cp += 0x20u;
                } else if (cp == 0x0401u) {
                    cp = 0x0451u;
                }
                out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
                out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
                i += 2u;
            } else {
                out.push_back(static_cast<char>(b));
                ++i;
            }
        } else {
            out.push_back(static_cast<char>(b));
            ++i;
        }
    }
    return out;
}

inline bool IsFuelMismatchChat(std::string_view line)
{
    if (line.empty()) return false;
    const std::string low = ToLowerUtf8(line);
    if (low.find("\xd1\x82\xd0\xbe\xd0\xbf\xd0\xbb\xd0\xb8\xd0\xb2") == std::string::npos) { // "топлив"
        return false;
    }
    return low.find("\xd0\xbd\xd0\xb5 \xd0\xbf\xd0\xbe\xd0\xb4\xd1\x85\xd0\xbe\xd0\xb4\xd0\xb8\xd1\x82") != std::string::npos || // "не подходит"
           low.find("\xd0\xbd\xd0\xb5\xd0\xbf\xd0\xbe\xd0\xb4\xd1\x85\xd0\xbe\xd0\xb4\xd1\x8f\xd1\x89") != std::string::npos || // "неподходящ"
           low.find("\xd0\xbd\xd0\xb5\xd0\xb2\xd0\xb5\xd1\x80\xd0\xbd") != std::string::npos; // "неверн"
}

class CarUtilsController {
public:
    void SetConfig(const Config& cfg)
    {
        cfg_ = cfg;
    }

    const Config& GetConfig() const
    {
        return cfg_;
    }

    void SetAutoBelt(bool enabled)
    {
        cfg_.autoBelt = enabled;
        if (!enabled) needBelt_ = false;
    }

    void SetAutoLock(bool enabled)
    {
        cfg_.autoLock = enabled;
        if (!enabled) needLock_ = false;
    }

    void SetAutoEngine(bool enabled)
    {
        cfg_.autoEngine = enabled;
        if (!enabled) needEngine_ = false;
    }

    void SetAutoLockPassenger(bool enabled)
    {
        cfg_.autoLockPassenger = enabled;
        if (inVehicle_ && !isDriver_ && enabled && !hasAlarm_ && !lockDone_ &&
            IsBeltAndLockApplicable(vehicleType_) && !(hudKnown_ && lastDoorsLocked_)) {
            needLock_ = true;
        } else if (!enabled && inVehicle_ && !isDriver_) {
            needLock_ = false;
        }
    }

    void SetAutoRefuel(bool enabled)
    {
        cfg_.autoRefuel = enabled;
        if (!enabled) {
            pendingRefuel_ = RefuelCommand{};
            pendingRefuelReadyAtMs_ = 0u;
        }
    }

    void LoadLearnedFuels(std::string_view serialized)
    {
        learnedFuels_.clear();
        learnedDirty_ = false;
        size_t pos = 0;
        while (pos < serialized.size() && learnedFuels_.size() < kMaxLearnedFuels) {
            const size_t comma = serialized.find(',', pos);
            const std::string_view item = (comma == std::string_view::npos)
                ? serialized.substr(pos)
                : serialized.substr(pos, comma - pos);
            pos = (comma == std::string_view::npos) ? serialized.size() : (comma + 1u);

            const size_t colon = item.find(':');
            if (colon == std::string_view::npos || colon == 0u || colon + 1u >= item.size()) {
                continue;
            }
            const int32_t modelId = ParsePositiveInt32(item.substr(0, colon));
            const int32_t fuelVal = ParsePositiveInt32(item.substr(colon + 1u));
            if (modelId > 0 && IsPetrolFuel(static_cast<uint32_t>(fuelVal))) {
                SetLearnedFuelInternal(modelId, static_cast<uint32_t>(fuelVal));
            }
        }
    }

    std::string SerializeLearnedFuels() const
    {
        std::string out;
        for (size_t i = 0; i < learnedFuels_.size(); ++i) {
            if (i > 0u) out.push_back(',');
            out += std::to_string(learnedFuels_[i].first);
            out.push_back(':');
            out += std::to_string(learnedFuels_[i].second);
        }
        return out;
    }

    bool TakeLearnedFuelsDirty()
    {
        const bool dirty = learnedDirty_;
        learnedDirty_ = false;
        return dirty;
    }

    uint32_t GetLearnedFuel(int32_t modelId) const
    {
        if (modelId <= 0) return WS_VEH_FUEL_UNKNOWN;
        const auto it = std::lower_bound(
            learnedFuels_.begin(), learnedFuels_.end(), modelId,
            [](const auto& entry, int32_t id) { return entry.first < id; });
        if (it != learnedFuels_.end() && it->first == modelId) {
            return it->second;
        }
        return WS_VEH_FUEL_UNKNOWN;
    }

    void OnChatLine(std::string_view line, uint64_t nowMs)
    {
        if (!IsFuelMismatchChat(line)) return;
        if (!IsPetrolFuel(lastRefuelFuel_)) return;
        if (nowMs < lastRefuelAtMs_ || (nowMs - lastRefuelAtMs_) > kFuelMismatchWindowMs) {
            return;
        }
        if (rejectedFuelModelId_ != lastRefuelModelId_) {
            rejectedFuelMask_ = 0u;
            rejectedFuelModelId_ = lastRefuelModelId_;
        }
        rejectedFuelMask_ |= static_cast<uint8_t>(1u << lastRefuelFuel_);
        refuelInFlight_ = false;
    }

    RefuelCommand PollRefuel(uint64_t nowMs)
    {
        if (!pendingRefuel_.trigger) {
            return RefuelCommand{};
        }
        if (pendingRefuelReadyAtMs_ != 0u && nowMs < pendingRefuelReadyAtMs_) {
            return RefuelCommand{};
        }
        const RefuelCommand cmd = pendingRefuel_;
        pendingRefuel_ = RefuelCommand{};
        pendingRefuelReadyAtMs_ = 0u;
        if (IsPetrolFuel(cmd.fuelType)) {
            refuelInFlight_ = true;
            lastRefuelModelId_ = (currentModelId_ > 0) ? currentModelId_ : rejectedFuelModelId_;
            lastRefuelFuel_ = cmd.fuelType;
            lastRefuelAtMs_ = nowMs;
        }
        return cmd;
    }

    RefuelCommand TakePendingRefuel()
    {
        return PollRefuel(pendingRefuelReadyAtMs_);
    }

    void OnVehicleEvent(uint32_t reason, const WsVehicleState& state, uint64_t nowMs)
    {
        if (state.in_vehicle != 0u) {
            if (state.model_id > 0) {
                currentModelId_ = state.model_id;
            }
            if ((state.source_flags & WS_VEH_SRC_UE5) != 0u) {
                lastSpeedKmh_ = (state.speed_kmh >= 0.0f) ? state.speed_kmh : 0.0f;
            }
        }

        if (state.struct_size >= sizeof(WsVehicleState)) {
            if (state.fuel_ui_state == WS_FUEL_STATE_CLOSED) {
                refuelInFlight_ = false;
                refuelRequestedForCurrentOpen_ = false;
                pendingRefuel_ = RefuelCommand{};
                pendingRefuelReadyAtMs_ = 0u;
            } else if (reason == WS_VEH_EV_FUEL_UI &&
                       state.fuel_ui_state == WS_FUEL_STATE_FINISHED) {
                if (refuelInFlight_ && IsPetrolFuel(lastRefuelFuel_)) {
                    if (lastRefuelModelId_ > 0 &&
                        SetLearnedFuelInternal(lastRefuelModelId_, lastRefuelFuel_)) {
                        learnedDirty_ = true;
                    }
                    refuelInFlight_ = false;
                    rejectedFuelMask_ = 0u;
                    lastRefuelFuel_ = WS_VEH_FUEL_UNKNOWN;
                }
            } else if (reason == WS_VEH_EV_FUEL_UI &&
                       state.fuel_ui_state == WS_FUEL_STATE_OPEN) {
                const int32_t effModel = (state.model_id > 0) ? state.model_id : currentModelId_;
                if (effModel != rejectedFuelModelId_) {
                    rejectedFuelMask_ = 0u;
                    rejectedFuelModelId_ = effModel;
                }
                const bool tankNotFull =
                    (state.fuel_ui_max_tank <= 0.0f || state.fuel_ui_tank < state.fuel_ui_max_tank);

                if (refuelInFlight_) {
                    if (IsPetrolFuel(lastRefuelFuel_)) {
                        rejectedFuelMask_ |= static_cast<uint8_t>(1u << lastRefuelFuel_);
                    }
                    refuelInFlight_ = false;
                    refuelRequestedForCurrentOpen_ = false;
                    if (cfg_.autoRefuel && tankNotFull &&
                        state.fuel_station_type == WS_FUEL_STATION_PETROL) {
                        const uint32_t nextFuel = PickNextPetrolFuel(effModel, state.fuel_type, rejectedFuelMask_);
                        if (nextFuel != WS_VEH_FUEL_UNKNOWN) {
                            refuelRequestedForCurrentOpen_ = true;
                            pendingRefuel_ = {true, nextFuel, 100u};
                            pendingRefuelReadyAtMs_ = nowMs + kRefuelRetryDelayMs;
                        }
                    }
                } else if (!refuelRequestedForCurrentOpen_ && cfg_.autoRefuel && tankNotFull) {
                    if (state.fuel_station_type == WS_FUEL_STATION_ELECTRO) {
                        refuelRequestedForCurrentOpen_ = true;
                        pendingRefuel_ = {true, WS_VEH_FUEL_ELECTRO, 100u};
                        pendingRefuelReadyAtMs_ = 0u;
                    } else {
                        uint32_t targetFuel = PickNextPetrolFuel(effModel, state.fuel_type, rejectedFuelMask_);
                        if (targetFuel == WS_VEH_FUEL_UNKNOWN && rejectedFuelMask_ != 0u) {
                            rejectedFuelMask_ = 0u;
                            targetFuel = PickNextPetrolFuel(effModel, state.fuel_type, 0u);
                        }
                        if (targetFuel != WS_VEH_FUEL_UNKNOWN) {
                            refuelRequestedForCurrentOpen_ = true;
                            pendingRefuel_ = {true, targetFuel, 100u};
                            pendingRefuelReadyAtMs_ = 0u;
                        }
                    }
                }
            }
        }

        if (reason == WS_VEH_EV_FUEL_UI) {
            return;
        }

        if (reason == WS_VEH_EV_EXIT || state.in_vehicle == 0u) {
            ResetSession();
            return;
        }

        const bool hudNow = (state.source_flags & WS_VEH_SRC_HUD) != 0u;

        if (reason == WS_VEH_EV_ENTER || !inVehicle_) {
            ResetSession();
            inVehicle_ = true;
            isDriver_ = (state.is_driver != 0u);
            vehicleType_ = state.vehicle_type;
            currentModelId_ = state.model_id;
            lastSpeedKmh_ = ((state.source_flags & WS_VEH_SRC_UE5) != 0u && state.speed_kmh >= 0.0f)
                ? state.speed_kmh
                : 0.0f;
            hasAlarm_ = (state.has_alarm != 0u);
            hudKnown_ = hudNow;
            lastDoorsLocked_ = (state.doors_locked != 0u);
            beltConfirmed_ = hudNow && (state.belt_on != 0u);
            lockDone_ = hudNow && (state.doors_locked != 0u);
            engineDone_ = (state.engine_on != 0u);
            enteredAtMs_ = nowMs;

            if (IsBeltAndLockApplicable(vehicleType_)) {
                if (cfg_.autoBelt && !beltConfirmed_) {
                    needBelt_ = true;
                }
                if (cfg_.autoLock && !hasAlarm_ && !lockDone_ &&
                    (isDriver_ || cfg_.autoLockPassenger)) {
                    needLock_ = true;
                }
            }
            if (cfg_.autoEngine && isDriver_ && !engineDone_) {
                needEngine_ = true;
            }
            return;
        }

        isDriver_ = (state.is_driver != 0u);
        vehicleType_ = state.vehicle_type;
        if (state.model_id > 0) {
            currentModelId_ = state.model_id;
        }
        if (state.has_alarm != 0u) {
            hasAlarm_ = true;
            needLock_ = false;
            lockDone_ = true;
        }
        if (hudNow) {
            hudKnown_ = true;
            lastDoorsLocked_ = (state.doors_locked != 0u);
            if (state.belt_on != 0u) {
                beltConfirmed_ = true;
                needBelt_ = false;
            }
            if (state.doors_locked != 0u) {
                lockDone_ = true;
                needLock_ = false;
            }
        }
        if (state.engine_on != 0u) {
            engineDone_ = true;
            needEngine_ = false;
        }
        if (!IsBeltAndLockApplicable(vehicleType_)) {
            needBelt_ = false;
            needLock_ = false;
            beltConfirmed_ = true;
        }

        if (reason == WS_VEH_EV_SEAT_CHANGE && isDriver_) {
            if (cfg_.autoLock && !hasAlarm_ && !lockDone_ &&
                IsBeltAndLockApplicable(vehicleType_) && !(hudKnown_ && lastDoorsLocked_)) {
                needLock_ = true;
            }
            if (cfg_.autoEngine && !engineDone_ && state.engine_on == 0u) {
                needEngine_ = true;
            }
        }
    }

    void OnSessionEnd()
    {
        ResetSession();
        rejectedFuelModelId_ = 0;
        rejectedFuelMask_ = 0u;
        refuelInFlight_ = false;
        lastRefuelModelId_ = 0;
        lastRefuelFuel_ = WS_VEH_FUEL_UNKNOWN;
        lastRefuelAtMs_ = 0u;
    }

    ActionCommand PollActionCommand(uint64_t nowMs)
    {
        if (!inVehicle_) {
            return ActionCommand{};
        }
        if (nowMs < enteredAtMs_ || (nowMs - enteredAtMs_) < kEntryDelayMs) {
            return ActionCommand{};
        }
        if (lastActionAtMs_ != 0u &&
            (nowMs < lastActionAtMs_ || (nowMs - lastActionAtMs_) < kActionGapMs)) {
            return ActionCommand{};
        }

        if (IsBeltAndLockApplicable(vehicleType_) && cfg_.autoBelt && !beltConfirmed_) {
            if (needBelt_ && beltAttempts_ == 0u) {
                beltAttempts_ = 1u;
                beltAttemptedAtMs_ = nowMs;
                lastActionAtMs_ = nowMs;
                const bool moving = (lastSpeedKmh_ >= kMovingSpeedThresholdKmh);
                beltLastUsedCmd_ = moving;
                beltLastAttemptMoving_ = moving;
                if (!hudKnown_) {
                    needBelt_ = false;
                }
                return moving ? ActionCommand{0u, true}
                              : ActionCommand{WS_VEH_ACT_TOGGLE_BELT, false};
            }
            if (hudKnown_ && beltAttempts_ == 1u && beltAttempts_ < kMaxBeltAttempts) {
                const uint64_t retryWait = beltLastUsedCmd_ ? kBeltCmdRetryDelayMs : kBeltRetryDelayMs;
                if (nowMs >= beltAttemptedAtMs_ &&
                    (nowMs - beltAttemptedAtMs_) >= retryWait) {
                    beltAttempts_ = 2u;
                    beltAttemptedAtMs_ = nowMs;
                    lastActionAtMs_ = nowMs;
                    beltLastUsedCmd_ = true;
                    beltLastAttemptMoving_ = (lastSpeedKmh_ >= kMovingSpeedThresholdKmh);
                    if (!beltLastAttemptMoving_) {
                        needBelt_ = false;
                    }
                    return ActionCommand{0u, true};
                }
            }
            if (hudKnown_ && beltAttempts_ == 2u && beltAttempts_ < kMaxBeltAttempts &&
                beltLastAttemptMoving_ && lastSpeedKmh_ < kMovingSpeedThresholdKmh &&
                nowMs >= beltAttemptedAtMs_ &&
                (nowMs - beltAttemptedAtMs_) >= kBeltCmdRetryDelayMs) {
                beltAttempts_ = 3u;
                beltAttemptedAtMs_ = nowMs;
                lastActionAtMs_ = nowMs;
                beltLastUsedCmd_ = false;
                beltLastAttemptMoving_ = false;
                needBelt_ = false;
                return ActionCommand{WS_VEH_ACT_TOGGLE_BELT, false};
            }
        }

        if (needLock_ && cfg_.autoLock && !hasAlarm_ && !lockDone_ &&
            IsBeltAndLockApplicable(vehicleType_) &&
            (isDriver_ || cfg_.autoLockPassenger)) {
            needLock_ = false;
            lockDone_ = true;
            lastActionAtMs_ = nowMs;
            return ActionCommand{WS_VEH_ACT_TOGGLE_LOCK, false};
        }

        if (needEngine_ && cfg_.autoEngine && isDriver_ && !engineDone_) {
            needEngine_ = false;
            engineDone_ = true;
            lastActionAtMs_ = nowMs;
            return ActionCommand{WS_VEH_ACT_TOGGLE_ENGINE, false};
        }

        return ActionCommand{};
    }

    uint32_t PollAction(uint64_t nowMs)
    {
        const ActionCommand cmd = PollActionCommand(nowMs);
        return cmd.sendRemCommand ? WS_VEH_ACT_TOGGLE_BELT : cmd.vehicleAction;
    }

    bool HasPendingWork() const
    {
        if (pendingRefuel_.trigger) return true;
        if (!inVehicle_) return false;
        const bool beltPending =
            IsBeltAndLockApplicable(vehicleType_) && cfg_.autoBelt && !beltConfirmed_ &&
            (needBelt_ ||
             (hudKnown_ && beltAttempts_ == 1u) ||
             (hudKnown_ && beltAttempts_ == 2u && beltLastAttemptMoving_));
        const bool lockPending =
            needLock_ && cfg_.autoLock && !hasAlarm_ && !lockDone_ &&
            IsBeltAndLockApplicable(vehicleType_) &&
            (isDriver_ || cfg_.autoLockPassenger);
        const bool enginePending = needEngine_ && cfg_.autoEngine && isDriver_ && !engineDone_;
        return beltPending || lockPending || enginePending;
    }

    bool IsInVehicle() const { return inVehicle_; }
    bool IsDriver() const { return isDriver_; }
    bool HasAlarm() const { return hasAlarm_; }
    uint32_t BeltAttempts() const { return beltAttempts_; }

private:
    static int32_t ParsePositiveInt32(std::string_view sv)
    {
        if (sv.empty() || sv.size() > 9u) return 0;
        int32_t val = 0;
        for (char c : sv) {
            if (c < '0' || c > '9') return 0;
            val = val * 10 + (c - '0');
        }
        return val;
    }

    bool SetLearnedFuelInternal(int32_t modelId, uint32_t fuelType)
    {
        if (modelId <= 0 || !IsPetrolFuel(fuelType)) return false;
        const auto it = std::lower_bound(
            learnedFuels_.begin(), learnedFuels_.end(), modelId,
            [](const auto& entry, int32_t id) { return entry.first < id; });
        if (it != learnedFuels_.end() && it->first == modelId) {
            if (it->second == fuelType) return false;
            it->second = fuelType;
            return true;
        }
        if (learnedFuels_.size() >= kMaxLearnedFuels) {
            return false;
        }
        learnedFuels_.insert(it, {modelId, fuelType});
        return true;
    }

    uint32_t PickNextPetrolFuel(int32_t modelId, uint32_t dbFuel, uint8_t rejectedMask) const
    {
        const uint32_t learned = GetLearnedFuel(modelId);
        const uint32_t candidates[] = {
            learned,
            dbFuel,
            WS_VEH_FUEL_95,
            WS_VEH_FUEL_98,
            WS_VEH_FUEL_92,
            WS_VEH_FUEL_DT
        };
        for (uint32_t f : candidates) {
            if (!IsPetrolFuel(f)) continue;
            if ((rejectedMask & static_cast<uint8_t>(1u << f)) != 0u) continue;
            return f;
        }
        return WS_VEH_FUEL_UNKNOWN;
    }

    void ResetSession()
    {
        inVehicle_ = false;
        isDriver_ = false;
        vehicleType_ = WS_VEH_TYPE_UNKNOWN;
        currentModelId_ = 0;
        lastSpeedKmh_ = 0.0f;
        hasAlarm_ = false;
        hudKnown_ = false;
        lastDoorsLocked_ = false;
        enteredAtMs_ = 0u;
        lastActionAtMs_ = 0u;
        beltAttemptedAtMs_ = 0u;
        beltAttempts_ = 0u;
        beltConfirmed_ = false;
        beltLastUsedCmd_ = false;
        beltLastAttemptMoving_ = false;
        needBelt_ = false;
        needLock_ = false;
        lockDone_ = false;
        needEngine_ = false;
        engineDone_ = false;
        refuelRequestedForCurrentOpen_ = false;
        pendingRefuel_ = RefuelCommand{};
        pendingRefuelReadyAtMs_ = 0u;
    }

    Config cfg_{};
    bool inVehicle_ = false;
    bool isDriver_ = false;
    uint32_t vehicleType_ = WS_VEH_TYPE_UNKNOWN;
    int32_t currentModelId_ = 0;
    float lastSpeedKmh_ = 0.0f;
    bool hasAlarm_ = false;
    bool hudKnown_ = false;
    bool lastDoorsLocked_ = false;
    uint64_t enteredAtMs_ = 0u;
    uint64_t lastActionAtMs_ = 0u;
    uint64_t beltAttemptedAtMs_ = 0u;
    uint32_t beltAttempts_ = 0u;
    bool beltConfirmed_ = false;
    bool beltLastUsedCmd_ = false;
    bool beltLastAttemptMoving_ = false;
    bool needBelt_ = false;
    bool needLock_ = false;
    bool lockDone_ = false;
    bool needEngine_ = false;
    bool engineDone_ = false;
    bool refuelRequestedForCurrentOpen_ = false;
    RefuelCommand pendingRefuel_{};
    uint64_t pendingRefuelReadyAtMs_ = 0u;

    int32_t rejectedFuelModelId_ = 0;
    uint8_t rejectedFuelMask_ = 0u;
    bool refuelInFlight_ = false;
    int32_t lastRefuelModelId_ = 0;
    uint32_t lastRefuelFuel_ = WS_VEH_FUEL_UNKNOWN;
    uint64_t lastRefuelAtMs_ = 0u;

    std::vector<std::pair<int32_t, uint32_t>> learnedFuels_{};
    bool learnedDirty_ = false;
};

} // namespace wscarutils
