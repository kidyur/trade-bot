#ifndef TRADE_APP_SESSION_REGISTRY_HPP
#define TRADE_APP_SESSION_REGISTRY_HPP

#include <interact/account_registry.hpp>
#include <interact/config_manager.hpp>

#include <core/engine.hpp>
#include <core/trading_strategy.hpp>

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <cstdint>
#include <vector>

enum class StrategyKind {
    Simple,
    Ml,
};

enum class SessionState {
    Stopped,
    Running,
};

struct StrategyOption {
    StrategyKind kind;
    std::string name;
};

struct TradingSession {
    std::string name;
    std::string accountName;
    StrategyKind strategy;
    std::string ticker;
    std::string modelId;
    std::int32_t intervalSec = 0;
    SessionState state = SessionState::Stopped;
    bool registeredInEngine = false;
    bool persisted = false;
};

class SessionRegistry {
public:
    SessionRegistry(
        Engine& engine,
        AccountRegistry& accounts,
        ConfigManager& config,
        std::filesystem::path path
    );

    ~SessionRegistry();

    std::size_t load();

    void add(
        std::string name,
        std::string accountName,
        StrategyKind strategy,
        std::string ticker,
        std::int32_t intervalSec,
        bool persist,
        std::string modelId = {}
    );

    void start(const std::string& name);

    void stop(const std::string& name);

    void kill(const std::string& name);

    void shutdown() noexcept;

    bool contains(const std::string& name) const;

    TradingSession* find(const std::string& name);

    const TradingSession* find(
        const std::string& name
    ) const;

    const std::vector<TradingSession>& all() const;

    std::vector<std::string> displayOrder() const;

    static const std::vector<StrategyOption>&
    availableStrategies();

    static std::string strategyName(StrategyKind kind);

private:
    Engine& engine_;
    AccountRegistry& accounts_;
    ConfigManager& configManager_;
    std::filesystem::path path_;
    std::vector<TradingSession> sessions_;

    static std::optional<StrategyKind> parseStrategy(
        const std::string& value
    );

    static std::shared_ptr<TradingStrategy> createStrategy(
        const TradingSession& session
    );

    IniFile persistedIni() const;

    void savePersisted() const;
};

#endif
