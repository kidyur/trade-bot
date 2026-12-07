#include <interact/session_registry.hpp>

#include <strategies/simple_strategy.hpp>
#include <strategies/ml_strategy.hpp>

#include <algorithm>
#include <stdexcept>
#include <utility>
#include <cstdint>

SessionRegistry::SessionRegistry(
    Engine& engine,
    AccountRegistry& accounts,
    ConfigManager& config,
    std::filesystem::path path
)
    : engine_(engine)
    , accounts_(accounts)
    , configManager_(config)
    , path_(std::move(path))
{
}

SessionRegistry::~SessionRegistry()
{
    shutdown();
}

const std::vector<StrategyOption>&
SessionRegistry::availableStrategies()
{
    static const std::vector<StrategyOption> strategies{
        {
            .kind = StrategyKind::Simple,
            .name = "SimpleStrategy",
        },
        {
            .kind = StrategyKind::Ml,
            .name = "MlStrategy",
        },
    };

    return strategies;
}

std::string SessionRegistry::strategyName(StrategyKind kind)
{
    for (const auto& option : availableStrategies()) {
        if (option.kind == kind) {
            return option.name;
        }
    }

    throw std::logic_error("unknown strategy");
}

std::optional<StrategyKind> SessionRegistry::parseStrategy(
    const std::string& value
)
{
    for (const auto& option : availableStrategies()) {
        if (option.name == value) {
            return option.kind;
        }
    }

    return std::nullopt;
}

std::shared_ptr<TradingStrategy> SessionRegistry::createStrategy(
    const TradingSession& session
)
{
    switch (session.strategy) {
    case StrategyKind::Simple:
        return std::make_shared<SimpleStrategy>();
    case StrategyKind::Ml:
        return std::make_shared<MlStrategy>(session.modelId);
    }

    throw std::logic_error("unknown strategy");
}

IniFile SessionRegistry::persistedIni() const
{
    IniFile ini;

    for (const auto& session : sessions_) {
        if (!session.persisted) {
            continue;
        }

        IniSection section;
        section.name = session.name;

        section.values["ACCOUNT"] = session.accountName;

        section.values["STRATEGY"] =
            strategyName(session.strategy);

        section.values["TICKER"] = session.ticker;
        if (!session.modelId.empty()) {
            section.values["MODEL_ID"] = session.modelId;
        }

        section.values["INTERVAL_SEC"] =
            std::to_string(session.intervalSec);

        ini.push_back(std::move(section));
    }

    return ini;
}

void SessionRegistry::savePersisted() const
{
    configManager_.save(path_, persistedIni());
}

std::size_t SessionRegistry::load()
{
    const IniFile ini = configManager_.load(path_);

    std::size_t loaded = 0;
    bool pruned = false;

    for (const auto& section : ini) {
        const auto accountName =
            configManager_.value(section, "ACCOUNT");

        const auto strategyText =
            configManager_.value(section, "STRATEGY");

        const auto ticker =
            configManager_.value(section, "TICKER");

        const auto intervalText =
            configManager_.value(section, "INTERVAL_SEC");

        if (!accountName || !strategyText ||
            !ticker || !intervalText) {
            pruned = true;
            continue;
        }

        if (!accounts_.contains(*accountName)) {
            pruned = true;
            continue;
        }

        const auto strategy = parseStrategy(*strategyText);

        if (!strategy.has_value()) {
            pruned = true;
            continue;
        }

        std::int32_t intervalSec = 0;

        try {
            std::size_t pos = 0;

            intervalSec =
                std::stoi(*intervalText, &pos);

            if (pos != intervalText->size() ||
                intervalSec <= 0) {
                throw std::invalid_argument(
                    "invalid interval"
                );
            }
        } catch (const std::exception&) {
            pruned = true;
            continue;
        }

        if (contains(section.name)) {
            pruned = true;
            continue;
        }

        sessions_.push_back({
            .name = section.name,
            .accountName = *accountName,
            .strategy = *strategy,
            .ticker = *ticker,
            .modelId = configManager_.value(section, "MODEL_ID").value_or(""),
            .intervalSec = intervalSec,
            .state = SessionState::Stopped,
            .registeredInEngine = false,
            .persisted = true,
        });

        ++loaded;
    }

    if (pruned) {
        savePersisted();
    }

    return loaded;
}

void SessionRegistry::add(
    std::string name,
    std::string accountName,
    StrategyKind strategy,
    std::string ticker,
    std::int32_t intervalSec,
    bool persist,
    std::string modelId
)
{
    if (contains(name)) {
        throw std::invalid_argument(
            "session with this name already exists"
        );
    }

    if (!accounts_.contains(accountName)) {
        throw std::invalid_argument("unknown account");
    }

    if (intervalSec <= 0) {
        throw std::invalid_argument(
            "interval must be positive"
        );
    }

    sessions_.push_back({
        .name = std::move(name),
        .accountName = std::move(accountName),
        .strategy = strategy,
        .ticker = std::move(ticker),
        .modelId = std::move(modelId),
        .intervalSec = intervalSec,
        .state = SessionState::Stopped,
        .registeredInEngine = false,
        .persisted = persist,
    });

    if (!persist) {
        return;
    }

    try {
        savePersisted();
    } catch (...) {
        sessions_.back().persisted = false;
        throw;
    }
}

void SessionRegistry::start(const std::string& name)
{
    TradingSession* session = find(name);

    if (session == nullptr) {
        throw std::invalid_argument("unknown session");
    }

    if (session->state == SessionState::Running) {
        return;
    }

    const AccountProfile* account =
        accounts_.find(session->accountName);

    if (account == nullptr) {
        throw std::invalid_argument(
            "session references unknown account"
        );
    }

    if (session->registeredInEngine) {
        engine_.resume(session->name);
    } else {
        auto strategy = createStrategy(*session);

        engine_.start(
            session->name,
            std::move(strategy),
            session->ticker,
            account->client,
            session->intervalSec
        );

        session->registeredInEngine = true;
    }

    session->state = SessionState::Running;
}

void SessionRegistry::stop(const std::string& name)
{
    TradingSession* session = find(name);

    if (session == nullptr) {
        throw std::invalid_argument("unknown session");
    }

    if (session->state == SessionState::Stopped) {
        return;
    }

    engine_.stop(session->name);
    session->state = SessionState::Stopped;
}

void SessionRegistry::kill(const std::string& name)
{
    const auto it = std::find_if(
        sessions_.begin(),
        sessions_.end(),
        [&](const TradingSession& session) {
            return session.name == name;
        }
    );

    if (it == sessions_.end()) {
        return;
    }

    const bool wasPersisted = it->persisted;

    if (it->registeredInEngine) {
        engine_.kill(it->name);
    }

    sessions_.erase(it);

    if (wasPersisted) {
        savePersisted();
    }
}

void SessionRegistry::shutdown() noexcept
{
    for (auto& session : sessions_) {
        if (!session.registeredInEngine) {
            continue;
        }

        try {
            engine_.kill(session.name);
        } catch (const std::exception&) {
        }

        session.registeredInEngine = false;
        session.state = SessionState::Stopped;
    }
}

bool SessionRegistry::contains(const std::string& name) const
{
    return find(name) != nullptr;
}

TradingSession* SessionRegistry::find(const std::string& name)
{
    const auto it = std::find_if(
        sessions_.begin(),
        sessions_.end(),
        [&](const TradingSession& session) {
            return session.name == name;
        }
    );

    return it == sessions_.end() ? nullptr : &*it;
}

const TradingSession* SessionRegistry::find(
    const std::string& name
) const
{
    const auto it = std::find_if(
        sessions_.begin(),
        sessions_.end(),
        [&](const TradingSession& session) {
            return session.name == name;
        }
    );

    return it == sessions_.end() ? nullptr : &*it;
}

const std::vector<TradingSession>& SessionRegistry::all() const
{
    return sessions_;
}

std::vector<std::string> SessionRegistry::displayOrder() const
{
    std::vector<std::string> result;
    result.reserve(sessions_.size());

    for (const auto& session : sessions_) {
        if (session.state == SessionState::Running) {
            result.push_back(session.name);
        }
    }

    for (const auto& session : sessions_) {
        if (session.state == SessionState::Stopped) {
            result.push_back(session.name);
        }
    }

    return result;
}
