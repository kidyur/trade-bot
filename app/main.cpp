#include <interact/account_registry.hpp>
#include <interact/config_manager.hpp>
#include <interact/console_interface.hpp>
#include <interact/encryption_manager.hpp>
#include <interact/session_registry.hpp>

#include <core/engine.hpp>

#include <stdlib.h>
#include <filesystem>
#include <string>

int main()
{
    const std::filesystem::path configDir = std::string(std::getenv("HOME")) + "/.tradecfg/";
    ConfigManager config(configDir);
    EncryptionManager encryption;

    AccountRegistry accounts(
        config,
        encryption,
        configDir.string() + "accounts.enc"
    );

    Engine& engine = Engine::getInstance();

    SessionRegistry sessions(
        engine,
        accounts,
        config,
        configDir.string() + "sessions.ini"
    );

    ConsoleInterface console(
        accounts,
        sessions,
        config
    );

    return console.run();
}
