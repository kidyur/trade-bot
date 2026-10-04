
#include "tbank_grpc_transport.hpp"


GrpcTransport::GrpcTransport(std::string token,
                std::string accountId)
    : token_(std::move(token)),
        accountId_(std::move(accountId)) {}


InstrumentInfo GrpcTransport::getInstrument(
    const std::string& /*ticker*/) {
    throw std::runtime_error(
        "GrpcTransport requires T-Invest generated protobuf/"
        "gRPC C++ stubs. TBankRestTransport is fully functional in "
        "this one-file example.");
}


BuyResult GrpcTransport::buy(const InstrumentInfo& /*instrument*/,
                long long /*lots*/,
                double /*limitPrice*/) {
    throw std::runtime_error(
        "GrpcTransport requires T-Invest generated protobuf/"
        "gRPC C++ stubs. TBankRestTransport is fully functional in "
        "this one-file example.");
}