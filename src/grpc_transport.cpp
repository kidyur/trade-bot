
#include "grpc_transport.hpp"


GrpcTransport::GrpcTransport(std::string token,
                std::string accountId)
    : token_(std::move(token)),
        accountId_(std::move(accountId)) {}


SecurityInfo GrpcTransport::getSecurity(
    const std::string& /*ticker*/) {
    throw std::runtime_error(
        "GrpcTransport requires T-Invest generated protobuf/"
        "gRPC C++ stubs. RestTransport is fully functional in "
        "this one-file example.");
}


BuyResult GrpcTransport::buy(const SecurityInfo& /*security*/,
                long long /*lots*/,
                double /*limitPrice*/) {
    throw std::runtime_error(
        "GrpcTransport requires T-Invest generated protobuf/"
        "gRPC C++ stubs. RestTransport is fully functional in "
        "this one-file example.");
}