# Trade Bot

Trade Bot is a C++20 project for interacting with the T-Bank Invest API over gRPC.  
It provides reusable market/account abstractions together with command-line tools for trading and historical market data export.  
The project currently supports instrument lookup, account information, buy/sell orders, and candle retrieval.

## Installation

### 1. Install system dependencies

Ubuntu/Debian:

```bash
sudo apt update

sudo apt install \
    build-essential \
    cmake \
    libprotobuf-dev \
    protobuf-compiler \
    protobuf-compiler-grpc \
    libgrpc++-dev
```

### 2. Clone the project

```bash
git clone <repository-url>
cd trade
```

### 3. Configure the build

```bash
cmake \
    -S . \
    -B build/release \
    -DCMAKE_BUILD_TYPE=Release
```

### 4. Build

```bash
cmake --build build/debug 
```

### 5. Configure T-Bank credentials

```bash
export TBANK_READ_TOKEN="..."
export TBANK_TRADING_TOKEN="..."
export TBANK_ACCOUNT_ID="..."
```


## `tbank_client`

`tbank_client` is the command-line interface for account information and trading operations.

### Account information

```bash
./build/debug/tools/tbank_client info
```

Displays:

- portfolio value;
- available cash;
- current positions;
- position quantity and lot count;
- current price and position value.

### Buy by lot count

```bash
./build/debug/tools/tbank_client buy LQDT --lots 1
```

### Sell by cash value

```bash
./build/debug/tools/tbank_client sell LQDT --cash 100
```


## `candles_export`

`candles_export` downloads historical candles from T-Bank Invest and exports them to CSV.

The arguments specify:

```bash
candles_export <ticker> <history> <interval>
```

Example:

```bash
./build/debug/tools/candles_export LQDT 3h 1m
```

