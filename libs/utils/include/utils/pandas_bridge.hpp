#ifndef TRADE_BOT_PANDAS_BRIDGE_HPP
#define TRADE_BOT_PANDAS_BRIDGE_HPP


#include <string>
#include <vector>

#include <core/types.hpp>

void candlesToCsv(
    const std::vector<Candle>& candles,
    const std::string& filePath
);


#endif /*TRADE_BOT_PANDAS_BRIDGE_HPP*/