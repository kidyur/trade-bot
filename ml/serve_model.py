#!/usr/bin/env python3
"""Serve a deterministic candle-based placeholder over local gRPC."""

from concurrent import futures
import math

import grpc

import prediction_pb2
import prediction_pb2_grpc


ADDRESS = "127.0.0.1:50051"


class Predictor(prediction_pb2_grpc.PredictorServicer):
    def Predict(self, request, context):
        candles = request.candles
        if not request.ticker or request.interval_seconds != 60 or len(candles) < 2:
            context.abort(
                grpc.StatusCode.INVALID_ARGUMENT,
                "expected ticker and at least two minute candles",
            )

        if any(a.unix_time_seconds >= b.unix_time_seconds for a, b in zip(candles, candles[1:])):
            context.abort(grpc.StatusCode.INVALID_ARGUMENT, "expected chronological candles")

        previous, latest = candles[-2:]
        if not math.isfinite(previous.close) or not math.isfinite(latest.close):
            context.abort(grpc.StatusCode.INVALID_ARGUMENT, "closing prices must be finite")

        p_up = 0.5
        if latest.close > previous.close:
            p_up = 0.7
        elif latest.close < previous.close:
            p_up = 0.3

        return prediction_pb2.PredictResponse(
            p_up=p_up,
            last_candle_unix_time_seconds=latest.unix_time_seconds,
        )


def main():
    server = grpc.server(
        futures.ThreadPoolExecutor(max_workers=4),
        options=(("grpc.so_reuseport", 0),),
    )
    prediction_pb2_grpc.add_PredictorServicer_to_server(Predictor(), server)
    server.add_insecure_port(ADDRESS)
    server.start()
    print(f"Prediction stub listening at {ADDRESS}", flush=True)
    try:
        server.wait_for_termination()
    except KeyboardInterrupt:
        server.stop(grace=0).wait()


if __name__ == "__main__":
    main()
