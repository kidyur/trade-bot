# Архитектура Trade Bot по C4

## C1. Системный контекст

```mermaid
flowchart LR
    operator["Пользователь<br/>Настраивает и запускает торговые сессии"]
    trade["Trade Bot<br/>Локальное приложение для алгоритмической торговли"]
    broker["Т-Банк Инвестиции<br/>Внешняя брокерская система"]

    operator -->|"Управляет счетами и сессиями,<br/>смотрит сигналы через терминал"| trade
    trade -->|"Запрашивает инструменты, свечи и портфель,<br/>отправляет заявки по поддерживаемым сценариям"| broker
```

## C2. Контейнеры

```mermaid
flowchart LR
    operator["Пользователь"]
    broker["T-Invest API<br/>Внешняя система"]

    subgraph trade["Trade Bot"]
        cli["Консольное приложение app<br/>C++20<br/>Счета, сессии и торговые стратегии"]
        predictor["Сервис прогнозирования serve_model.py<br/>Python · CatBoost<br/>Считает признаки и вероятность роста"]
        config[("Локальная конфигурация<br/>accounts.enc · sessions.ini")]
        models[("Файлы моделей<br/>ml/models/*.cbm")]
    end

    operator -->|"Команды и параметры сессии"| cli
    cli -->|"Инструменты, свечи, счета и заявки<br/>gRPC с TLS"| broker
    cli -->|"Predict: свечи, тикер и model_id<br/>gRPC · 127.0.0.1:50051"| predictor
    predictor -->|"p_up и время последней свечи<br/>ответ Predict"| cli
    cli -->|"Читает и сохраняет локальные настройки"| config
    predictor -->|"Загружает при старте"| models
```

`app` и `serve_model.py` запускаются отдельно. Файлы конфигурации лежат в `~/.tradecfg/`. `accounts.enc` хранит учётные данные в зашифрованном виде, `sessions.ini` содержит параметры сессий.

## C3. Компоненты консольного приложения

```mermaid
flowchart LR
    operator["Пользователь"]
    broker["T-Invest API"]
    predictor["Сервис прогнозирования<br/>Python · CatBoost"]
    config[("Локальная конфигурация")]

    subgraph cli["Консольное приложение app · C++20"]
        ui["ConsoleInterface<br/>Меню и ввод параметров"]
        sessions["SessionRegistry<br/>Конфигурация и выбор стратегии"]
        accounts["AccountRegistry<br/>Профили счетов и создание Client"]
        storage["ConfigManager · EncryptionManager<br/>Файлы и шифрование учётных данных"]
        engine["Engine · TradingThread<br/>Жизненный цикл и периодический вызов стратегии"]
        simple["SimpleStrategy<br/>Реализация TradingStrategy"]
        ml["MlStrategy<br/>Реализация TradingStrategy"]
        client["Client<br/>Рыночные данные и обработка StrategyAdvice"]
        market["TBankMarket<br/>Реализация IMarket"]
    end

    operator --> ui
    ui --> sessions
    ui --> accounts
    ui --> storage
    sessions -->|"Получает Client для счёта"| accounts
    sessions -->|"Создаёт выбранную стратегию и запускает сессию"| engine
    sessions --> storage
    accounts --> storage
    accounts -->|"Создаёт Client с TBankMarket"| client
    storage --> config
    engine -->|"getAdvice через TradingStrategy"| simple
    engine -->|"getAdvice через TradingStrategy"| ml
    engine -->|"listenToAdvice"| client
    ml -->|"Запрашивает минутные свечи"| client
    ml -->|"Predict по gRPC"| predictor
    client -->|"Работает через IMarket"| market
    market -->|"gRPC с TLS"| broker
```

`app/main.cpp` собирает компоненты и запускает `ConsoleInterface`. Обычный цикл ML-сессии проходит через `TradingThread → MlStrategy::getAdvice → Client → TBankMarket` для получения свечей. Когда доступны 60 закрытых минутных свечей и появилась новая свеча, `MlStrategy` отправляет окно в Python. Сервис выбирает модель по `model_id` или тикеру, вычисляет признаки и возвращает `p_up`. C++ применяет пороги и выводит сигнал в журнал. Текущая ML-стратегия работает в dry-run, объём заявки равен нулю.

## Офлайн-подготовка модели

```mermaid
flowchart LR
    broker["T-Invest API"]
    export["candles_export<br/>C++"]
    candles[("CSV со свечами")]
    prepare["prepare_candles.py<br/>Признаки и target_up"]
    features[("CSV с признаками")]
    training["Обучение CatBoost<br/>Отдельный шаг"]
    models[("ml/models/*.cbm")]
    predictor["serve_model.py"]

    export -->|"Запрашивает историю"| broker
    export -->|"Записывает"| candles
    candles --> prepare
    prepare --> features
    features --> training
    training -->|"Сохранение весов"| models
    predictor -->|"Загрузка при старте"| models
```

Обучение CatBoost показано как отдельный шаг для получения `.cbm`. `ml/train_baseline.py` обучает базовую логистическую регрессию. `tools/tbank_client.cpp` предоставляет отдельные диагностические и ручные команды для T-Invest.
