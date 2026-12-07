#!/usr/bin/env python3
"""Serve CatBoost candle models over local gRPC.

Loads CatBoost models from ml/models/<MODEL_ID>.cbm and returns
p_up - the probability that the next one-minute candle closes up.

Model directory can be overridden with the ML_MODELS_DIR environment variable.

Run:
    pip install -r ml/requirements-inference.txt
    python ml/serve_model.py
"""

from concurrent import futures
import os

import grpc
import numpy as np
import pandas as pd
from catboost import CatBoostClassifier

import prediction_pb2
import prediction_pb2_grpc


ADDRESS = "127.0.0.1:50051"
WINDOW = 60  # one-minute candles needed for the rolling features

# Must match the columns the model was trained on, in the same order.
FEATURE_COLUMNS = [
    "log_ret",
    "body",
    "upper_wick",
    "lower_wick",
    "hl_range",
    "volume_z",
    "volume_ratio",
    "close_sma5_ratio",
    "close_sma15_ratio",
    "close_sma60_ratio",
]


def compute_features(df: pd.DataFrame) -> pd.DataFrame:
    """Same feature pipeline as ml/prepare_candles.py.

    Keep this in sync with the notebook that trained the model, otherwise
    predictions will silently diverge from the metrics you measured offline.
    """
    out = df.copy()
    close = out["close"]

    out["log_ret"] = np.log(close).diff()
    out["body"] = (out["close"] - out["open"]) / out["open"]
    out["upper_wick"] = (
        out["high"] - out[["open", "close"]].max(axis=1)
    ) / close
    out["lower_wick"] = (
        out[["open", "close"]].min(axis=1) - out["low"]
    ) / close
    out["hl_range"] = (out["high"] - out["low"]) / close

    vol_mean = out["volume"].rolling(20).mean()
    vol_std = out["volume"].rolling(20).std()
    out["volume_z"] = (out["volume"] - vol_mean) / vol_std
    out["volume_ratio"] = out["volume"] / vol_mean

    for window in (5, 15, 60):
        sma = close.rolling(window).mean()
        out[f"close_sma{window}_ratio"] = close / sma

    return out


def load_models(models_dir: str) -> dict:
    models = {}
    for filename in sorted(os.listdir(models_dir)):
        if not filename.lower().endswith(".cbm"):
            continue

        model_id = os.path.splitext(filename)[0].upper()
        if model_id in models:
            raise SystemExit(f"duplicate model ID {model_id} in {models_dir}")
        model = CatBoostClassifier()
        model.load_model(os.path.join(models_dir, filename))
        models[model_id] = model
        print(f"Loaded model {model_id} <- {filename}", flush=True)

    return models


class Predictor(prediction_pb2_grpc.PredictorServicer):
    def __init__(self, models: dict):
        self._models = models

    def Predict(self, request, context):
        candles = request.candles

        if not request.ticker or request.interval_seconds != 60:
            context.abort(
                grpc.StatusCode.INVALID_ARGUMENT,
                "expected a ticker and 60-second candles",
            )

        if len(candles) < WINDOW:
            context.abort(
                grpc.StatusCode.UNAVAILABLE,
                f"need at least {WINDOW} candles, got {len(candles)}",
            )

        if any(
            a.unix_time_seconds >= b.unix_time_seconds
            for a, b in zip(candles, candles[1:])
        ):
            context.abort(
                grpc.StatusCode.INVALID_ARGUMENT,
                "expected chronological candles",
            )

        model_id = (request.model_id or request.ticker).upper()
        model = self._models.get(model_id)
        if model is None:
            context.abort(
                grpc.StatusCode.NOT_FOUND,
                f"no model with ID {model_id}; "
                f"available: {sorted(self._models)}",
            )

        df = pd.DataFrame(
            [
                {
                    "open": c.open,
                    "high": c.high,
                    "low": c.low,
                    "close": c.close,
                    "volume": c.volume,
                }
                for c in candles
            ]
        )

        features = compute_features(df)
        row = features[FEATURE_COLUMNS].iloc[-1]

        if not np.isfinite(row.to_numpy()).all():
            context.abort(
                grpc.StatusCode.UNAVAILABLE,
                "not enough history for rolling features",
            )

        # Binary classifier: predict_proba returns [p_down, p_up].
        p_up = float(model.predict_proba(row.to_frame().T)[0][1])

        return prediction_pb2.PredictResponse(
            p_up=p_up,
            last_candle_unix_time_seconds=candles[-1].unix_time_seconds,
        )


def main():
    models_dir = os.environ.get(
        "ML_MODELS_DIR",
        os.path.join(os.path.dirname(os.path.abspath(__file__)), "models"),
    )

    models = load_models(models_dir)
    if not models:
        raise SystemExit(f"no .cbm models found in {models_dir}")

    server = grpc.server(
        futures.ThreadPoolExecutor(max_workers=4),
        options=(("grpc.so_reuseport", 0),),
    )
    prediction_pb2_grpc.add_PredictorServicer_to_server(Predictor(models), server)
    server.add_insecure_port(ADDRESS)
    server.start()
    print(f"Prediction server listening at {ADDRESS}", flush=True)

    try:
        server.wait_for_termination()
    except KeyboardInterrupt:
        server.stop(grace=0).wait()


if __name__ == "__main__":
    main()
