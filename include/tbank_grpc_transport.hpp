
#ifndef TRADE_BOT_TBANK_GRPC_TRANSPORT_HPP
#define TRADE_BOT_TBANK_GRPC_TRANSPORT_HPP

// Same protocol-independent contract as TBankRestTransport.
//
// A real C++ gRPC implementation of T-Invest needs the C++ classes generated
// from T-Invest .proto files (plus grpc++/protobuf). Those generated classes
// cannot honestly be embedded into this single source file without copying a
// large amount of generated code.
//
// Client itself does not need to change. Replace the body of these two
// methods with calls to InstrumentsService/MarketDataService/OrdersService
// stubs and then construct:
//
//   Client client(
//       std::make_unique<GrpcTransport>(token, accountId));
//

#include <stdexcept>
#include <string>
#include "itransport.hpp"
#include "types.hpp"


class GrpcTransport final : public ITransport {
public:
    GrpcTransport(std::string token,
                  std::string accountId = {});


    InstrumentInfo getInstrument(
        const std::string& /*ticker*/);


    BuyResult buy(const InstrumentInfo& /*instrument*/,
                  long long /*lots*/,
                  double /*limitPrice*/) override;

private:
    std::string token_;
    std::string accountId_;
};


#endif /*TRADE_BOT_TBANK_GRPC_TRANSPORT_HPP*/