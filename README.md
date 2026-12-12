# Trade

C++20 framework-application for building and running algorithmic trading strategies.

The project is currently under active development.

## Current functionality

- T-Bank Invest integration
- market data access
- broker account profiles
- trading sessions
- pluggable trading strategies
- local session configuration
- encrypted storage for broker credentials
- unit and integration tests

## Build

### Requirements

- C++20 compiler
- CMake 3.22+
- gRPC
- Protobuf
- OpenSSL
- GoogleTest for tests

### Configure and build

```bash
cmake -S . -B build/debug
cmake --build build/debug -j
```

Run the application from the generated build directory according to the
executable target configured in the root `CMakeLists.txt`.

## CatBoost prediction service

Save each binary CatBoost classifier as `ml/models/<MODEL_ID>.cbm`, for example
`ml/models/SBER.cbm` or `ml/models/sber_v2.cbm`. Use the ten input features from `ml/prepare_candles.py`
and train on one-minute candles with `target_up` labels 0 and 1.

From the repository root, install the Python gRPC tools, generate the Python
bindings, and start the local prediction service:

```bash
python -m pip install -r ml/requirements-inference.txt
python -m grpc_tools.protoc -Iml --python_out=ml --grpc_python_out=ml ml/prediction.proto
python ml/serve_model.py
```

The normal CMake build generates the C++ bindings. In the bot, create a session
with `MlStrategy` and start it while the service is running on
`127.0.0.1:50051`. It sends up to 60 closed one-minute candles and logs the
latest candle, `p_up`, and the corresponding signal. This strategy runs in dry
run mode with zero order lots. At the `Model ID` prompt, enter the filename
without `.cbm`, or press Enter to use the session ticker. Model IDs are
case-insensitive. The service loads models at startup, so restart it after
adding or replacing a model.

## T-Bank sandbox MVP

Run these commands from the repository root in Ubuntu or WSL Ubuntu. Use a
dedicated sandbox account and one runner per account.

```bash
sudo apt install build-essential cmake git libssl-dev libprotobuf-dev \
    protobuf-compiler libgrpc++-dev protobuf-compiler-grpc python3-venv
cmake -S . -B build/mvp
cmake --build build/mvp --target trade-sandbox -j 4
./build/mvp/app/trade-sandbox --help
```

In the first terminal, start the prediction service using the bundled SBER
model. Keep this terminal open while the runner is active.

```bash
python3 -m venv build/mvp/.venv
source build/mvp/.venv/bin/activate
python -m pip install -r ml/requirements-inference.txt
python -m grpc_tools.protoc -Iml --python_out=ml --grpc_python_out=ml \
    ml/prediction.proto
python -u ml/serve_model.py
```

In a second terminal, enter an API token with sandbox access. Open and fund an
account once, then keep the returned account ID for later runs.

TLS verification uses trusted roots available in the Ubuntu environment. If
the sandbox certificate chain fails verification, install the required root
CA in Ubuntu before running these commands.

```bash
read -rsp 'T-Bank sandbox token: ' TBANK_SANDBOX_TOKEN
printf '\n'
export TBANK_SANDBOX_TOKEN
account_id=$(./build/mvp/app/trade-sandbox open)
printf 'Sandbox account: %s\n' "$account_id"
./build/mvp/app/trade-sandbox fund "$account_id" 100000
./build/mvp/app/trade-sandbox run "$account_id" SBER
```

To reuse a virtual account, enter its ID in `account_id` and run the last
command. To select a different local model, pass its file stem as the final
argument after the ticker. Press Ctrl+C for a graceful stop.

The runner polls every ten seconds and evaluates each closed one-minute candle
once per run. It waits for fresh candle data. A buy signal at `p_up >= 0.65`
can open one lot from flat, and a sell signal at `p_up <= 0.35` can close one
held lot. The broker receives a limit fill-or-kill order at the quoted price.
The runner logs the signal, order status and executed lots. It always connects
to the sandbox endpoint.

If a request fails with a `request_id`, check its status before restarting.
The runner stops on an uncertain order result and blocks startup if the account
has active orders. Ctrl+C allows an admitted order request to finish.

```bash
./build/mvp/app/trade-sandbox status "$account_id" REQUEST_ID
```

## Tests

Run all enabled tests:

```bash
ctest --test-dir build/debug --output-on-failure
```

T-Bank integration tests require explicit configuration and real API
credentials. They must not submit real trading orders.

## Architecture

```text
Market Data
    |
    |  accountInfo(acc) or getCandles(timeFrom, timeTo);
    v
TradingStrategy
    |
    |  struct StrategyAdvice;
    v
Client
    |
    |  buy() or sell();
    v
IMarket
    |
    |  buy(lots) or sell(lots);
    v
ImplMarket
    |
    |  post(...);
    v
Broker's API
```

Main responsibilities:

- `TradingStrategy` decides what action should be taken.
- `Client` executes strategy decisions through `IMarket`.
- `Engine` manages trading sessions.
- `SessionRegistry` manages session definitions and their state.
- `AccountRegistry` manages broker accounts and clients.
- `ConfigManager` reads and writes local configuration.
- `EncryptionManager` handles encrypted credential storage.
- `ConsoleInterface` contains terminal UI logic.

External API types should not leak into `core`. Broker-specific protobuf and
gRPC code belongs inside broker adapters.

## Project structure

```text
trade/
├── libs/
│   ├── core/         # Client-server interfaces, management
│   ├── strategies/   # For user strategies
│   ├── interact/     # Everything about terminal UI/UX
│   ├── tbank/        # T-API IMarket implementation
│   └── utils/        # mostly for tools
├── tests/
│   ├── unit/
│   └── integration/
├── config/           # tokens and session configurations
└── tools/            # useful for creating your own strategies tools
```

## Configuration

Broker credentials are stored locally in encrypted form.

Trading session templates are stored separately from secrets.

## Notes for developers

Keep broker-specific code isolated behind `IMarket`.

Prefer public library headers such as:

```cpp
#include <core/client.hpp>
#include <core/imarket.hpp>
#include <tbank/tbank_market.hpp>
```

