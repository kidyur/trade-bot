#include <interact/account_registry.hpp>
#include <interact/config_manager.hpp>
#include <interact/console_interface.hpp>
#include <interact/encryption_manager.hpp>
#include <interact/session_registry.hpp>

#include <core/engine.hpp>

int main()
{
    ConfigManager config;
    EncryptionManager encryption;

    AccountRegistry accounts(
        config,
        encryption,
        "config/accounts.enc"
    );

    Engine& engine = Engine::getInstance();

    SessionRegistry sessions(
        engine,
        accounts,
        config,
        "config/sessions.ini"
    );

    ConsoleInterface console(
        accounts,
        sessions
    );

    return console.run();
}
