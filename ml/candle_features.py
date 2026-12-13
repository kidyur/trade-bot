"""Shared candle features for training and inference."""

import numpy as np
import pandas as pd


BASE_FEATURE_COLUMNS = [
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


LAG_FEATURES = ("log_ret", "body", "hl_range", "volume_z")
LAGS = (1, 2, 3, 5, 10)
FEATURE_COLUMNS = BASE_FEATURE_COLUMNS + [
    f"{feature}_lag_{lag}" for feature in LAG_FEATURES for lag in LAGS
]


def compute_features(df: pd.DataFrame) -> pd.DataFrame:
    """Calculate features on candles in chronological order."""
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

    for feature in LAG_FEATURES:
        for lag in LAGS:
            out[f"{feature}_lag_{lag}"] = out[feature].shift(lag)

    return out


