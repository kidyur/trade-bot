#!/usr/bin/env python3
"""Chronological baseline for candle direction prediction.

Uses only numpy/pandas (no scikit-learn required).

Input: the <name>_features.csv produced by prepare_candles.py.
The split is chronological (train on the past, test on the future),
which is mandatory for time series: random shuffling would leak.

Usage:
    python train_baseline.py SBER_30d_1m_features.csv
    python train_baseline.py SBER_30d_1m_features.csv --train-frac 0.7
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

import numpy as np
import pandas as pd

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

TARGET_COLUMN = "target_up"


def sigmoid(z: np.ndarray) -> np.ndarray:
    return 1.0 / (1.0 + np.exp(-np.clip(z, -40.0, 40.0)))


def fit_logistic_regression(
    x: np.ndarray,
    y: np.ndarray,
    learning_rate: float = 0.1,
    epochs: int = 3000,
    l2: float = 1e-3,
) -> tuple[np.ndarray, float]:
    n_samples, n_features = x.shape
    weights = np.zeros(n_features)
    bias = 0.0

    for _ in range(epochs):
        probabilities = sigmoid(x @ weights + bias)
        error = probabilities - y

        grad_w = (x.T @ error) / n_samples + l2 * weights
        grad_b = float(error.mean())

        weights -= learning_rate * grad_w
        bias -= learning_rate * grad_b

    return weights, bias


def roc_auc(y_true: np.ndarray, y_score: np.ndarray) -> float:
    """Rank-based ROC AUC (Mann-Whitney U)."""
    order = np.argsort(y_score)
    ranks = np.empty_like(order, dtype=float)
    ranks[order] = np.arange(1, len(y_score) + 1)

    positives = int(y_true.sum())
    negatives = len(y_true) - positives

    if positives == 0 or negatives == 0:
        return float("nan")

    rank_sum = float(ranks[y_true == 1].sum())
    return (rank_sum - positives * (positives + 1) / 2.0) / (
        positives * negatives
    )


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Chronological baseline model for candle direction."
    )
    parser.add_argument("features", type=Path, help="features CSV")
    parser.add_argument(
        "--train-frac",
        type=float,
        default=0.8,
        help="fraction of the oldest rows used for training (default: 0.8)",
    )
    args = parser.parse_args()

    if not args.features.exists():
        raise SystemExit(f"file not found: {args.features}")

    df = pd.read_csv(args.features)

    missing = [c for c in FEATURE_COLUMNS + [TARGET_COLUMN] if c not in df.columns]
    if missing:
        raise SystemExit(f"missing columns: {missing}")

    df = df.dropna(subset=FEATURE_COLUMNS + [TARGET_COLUMN])
    if df.empty:
        raise SystemExit("no usable rows after dropping NaN")

    x = df[FEATURE_COLUMNS].to_numpy(dtype=float)
    y = df[TARGET_COLUMN].to_numpy(dtype=float)

    split = int(len(df) * args.train_frac)
    if split < 10 or len(df) - split < 10:
        raise SystemExit(
            f"not enough rows for a split: total={len(df)}"
        )

    x_train, x_test = x[:split], x[split:]
    y_train, y_test = y[:split], y[split:]

    mean = x_train.mean(axis=0)
    std = x_train.std(axis=0)
    std[std == 0.0] = 1.0

    x_train = (x_train - mean) / std
    x_test = (x_test - mean) / std

    weights, bias = fit_logistic_regression(x_train, y_train)

    train_probabilities = sigmoid(x_train @ weights + bias)
    test_probabilities = sigmoid(x_test @ weights + bias)

    train_accuracy = float(((train_probabilities > 0.5) == y_train).mean())
    test_accuracy = float(((test_probabilities > 0.5) == y_test).mean())

    train_auc = roc_auc(y_train, train_probabilities)
    test_auc = roc_auc(y_test, test_probabilities)

    print(f"Rows:         {len(df)}")
    print(f"Train rows:   {len(y_train)}  (accuracy {train_accuracy:.3f}, AUC {train_auc:.3f})")
    print(f"Test rows:    {len(y_test)}  (accuracy {test_accuracy:.3f}, AUC {test_auc:.3f})")
    print(f"Base rate:    {float(y.mean()):.3f} (share of up moves)")
    print("\nLearned weights:")
    for name, weight in zip(FEATURE_COLUMNS, weights):
        print(f"  {name:22} {weight:+.4f}")
    print(f"  {'bias':22} {bias:+.4f}")

    if test_auc < 0.55:
        print(
            "\nNote: test AUC is close to 0.5 -> no usable edge yet. "
            "This is expected on a random-walk sample; real data and "
            "better features are needed."
        )

    return 0


if __name__ == "__main__":
    sys.exit(main())
