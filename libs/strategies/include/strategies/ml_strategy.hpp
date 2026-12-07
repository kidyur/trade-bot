#pragma once

#include <core/trading_strategy.hpp>

#include <chrono>
#include <memory>
#include <optional>

class MlStrategy final : public TradingStrategy {
public:
    explicit MlStrategy(std::string modelId = {});
    ~MlStrategy() override;

    StrategyAdvice getAdvice(
        std::shared_ptr<Client> client,
        const std::string& ticker
    ) override;

private:
    class PredictorClient;
    std::string modelId_;
    std::unique_ptr<PredictorClient> predictor_;
    std::optional<std::chrono::system_clock::time_point> lastPredictedCandle_;
};
