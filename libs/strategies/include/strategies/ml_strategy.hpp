#pragma once

#include <core/trading_strategy.hpp>

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>

class MlStrategy final : public TradingStrategy {
public:
    enum class Mode { DryRun, Sandbox };

    explicit MlStrategy(
        std::string modelId = {},
        Mode mode = Mode::DryRun
    );
    ~MlStrategy() override;

    StrategyAdvice getAdvice(
        std::shared_ptr<Client> client,
        const std::string& ticker
    ) override;

private:
    class PredictorClient;
    std::string modelId_;
    Mode mode_;
    std::int32_t maxPositionLots_;
    std::unique_ptr<PredictorClient> predictor_;
    std::optional<std::chrono::system_clock::time_point> lastPredictedCandle_;
};
