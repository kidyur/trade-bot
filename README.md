# trade-bot
Buy, sell, repeat. 


**Dependencies**:
* libcurl
* nlohmann/json


**Installation**:
1) `cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release`
2) `cmake -S . -B build/debug -DCMAKE_BUILD_TYPE=Debug`
3) `cmake --build build/$your_build_type # your_build_type is 'debug' or 'release'`


**Run**:
1) `export TINVEST_TOKEN='your_read_or_trade_token'`
2) `build/$your_build_type/main`

Now 'main' does:
1) gets current info about LQDT
2) gets info about LQDT candles for past three hours and prints to stdout
3) writes info about this interval to LQDT.csv file  


## Services

**candles_export** - get the data about candles in .csv format. Supports different 
ranges and intervals.