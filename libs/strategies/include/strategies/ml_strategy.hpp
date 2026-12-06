#pragma once

#include <core/trading_strategy.hpp>

#include <chrono>
#include <memory>
#include <optional>

class MlStrategy final : public TradingStrategy {
public:
    MlStrategy();
    ~MlStrategy() override;

    StrategyAdvice getAdvice(
        std::shared_ptr<Client> client,
        const std::string& ticker
    ) override;

private:
    class PredictorClient;
    std::unique_ptr<PredictorClient> predictor_;
    std::optional<std::chrono::system_clock::time_point> lastPredictedCandle_;
};
