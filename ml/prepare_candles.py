#!/usr/bin/env python3
"""Validate a T-Bank candle CSV export and build ML-ready features.

Input format (produced by tools/candles_export):
    time,open,high,low,close,volume
    2026-12-02T07:00:00Z,250.12,250.55,249.90,250.30,12345

Usage:
    python prepare_candles.py SBER_30d_1m.csv
    python prepare_candles.py SBER_30d_1m.csv --report-only
    python prepare_candles.py SBER_30d_1m.csv --horizon 5
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

import numpy as np
import pandas as pd

REQUIRED_COLUMNS = ["time", "open", "high", "low", "close", "volume"]


def load_candles(path: Path) -> pd.DataFrame:
    if not path.exists():
        raise SystemExit(f"file not found: {path}")

    df = pd.read_csv(path)

    missing = [c for c in REQUIRED_COLUMNS if c not in df.columns]
    if missing:
        raise SystemExit(
            f"missing columns {missing}; expected {REQUIRED_COLUMNS}"
        )

    df = df[REQUIRED_COLUMNS].copy()

    df["time"] = pd.to_datetime(df["time"], utc=True, format="ISO8601")

    for col in ("open", "high", "low", "close", "volume"):
        df[col] = pd.to_numeric(df[col], errors="coerce")

    return df


def validate(df: pd.DataFrame) -> tuple[list[str], list[str]]:
    issues: list[str] = []
    warnings: list[str] = []

    if df.empty:
        issues.append("dataset is empty")
        return issues, warnings

    feature_cols = ["open", "high", "low", "close", "volume"]

    nan_counts = df[feature_cols].isna().sum()
    for col, count in nan_counts.items():
        if count:
            issues.append(f"{count} NaN value(s) in column '{col}'")

    if df["time"].isna().any():
        issues.append(f"{int(df['time'].isna().sum())} unparsable timestamp(s)")

    if not df["time"].is_monotonic_increasing:
        issues.append("timestamps are not in ascending order")

    duplicates = int(df["time"].duplicated().sum())
    if duplicates:
        issues.append(f"{duplicates} duplicated timestamp(s)")

    valid = df.dropna(subset=feature_cols)
    if valid.empty:
        issues.append("no rows left after dropping NaN values")
        return issues, warnings

    bad_hl = valid[valid["high"] < valid["low"]]
    if len(bad_hl):
        issues.append(f"{len(bad_hl)} candle(s) with high < low")

    bad_high = valid[
        valid["high"] < valid[["open", "close"]].max(axis=1) - 1e-12
    ]
    if len(bad_high):
        issues.append(f"{len(bad_high)} candle(s) with high below open/close")

    bad_low = valid[
        valid["low"] > valid[["open", "close"]].min(axis=1) + 1e-12
    ]
    if len(bad_low):
        issues.append(f"{len(bad_low)} candle(s) with low above open/close")

    non_positive = valid[(valid[["open", "high", "low", "close"]] <= 0).any(axis=1)]
    if len(non_positive):
        issues.append(f"{len(non_positive)} candle(s) with non-positive price")

    negative_volume = valid[valid["volume"] < 0]
    if len(negative_volume):
        issues.append(f"{len(negative_volume)} candle(s) with negative volume")

    flat = valid[valid["high"] == valid["low"]]
    if len(flat):
        warnings.append(
            f"{len(flat)} flat candle(s) (high == low) - normal when "
            "there were no trades in that minute"
        )

    return issues, warnings


def describe(df: pd.DataFrame) -> dict:
    valid = df.dropna(subset=["open", "high", "low", "close", "volume"])

    diffs = valid["time"].diff().dropna()
    step = diffs.mode()
    step = step.iloc[0] if not step.empty else pd.Timedelta(0)

    per_day = valid.groupby(valid["time"].dt.date).size()

    log_ret = np.log(valid["close"]).diff().dropna()

    return {
        "rows": len(valid),
        "first": valid["time"].min(),
        "last": valid["time"].max(),
        "days": int(valid["time"].dt.date.nunique()),
        "candle_step": step,
        "days_min_rows": int(per_day.min()),
        "days_median_rows": float(per_day.median()),
        "days_max_rows": int(per_day.max()),
        "gaps": int((diffs > 2 * step).sum()) if step > pd.Timedelta(0) else 0,
        "price_min": float(valid["low"].min()),
        "price_max": float(valid["high"].max()),
        "close_mean": float(valid["close"].mean()),
        "volume_median": float(valid["volume"].median()),
        "return_mean": float(log_ret.mean()),
        "return_std": float(log_ret.std()),
        "return_skew": float(log_ret.skew()),
        "return_kurt": float(log_ret.kurt()),
        "return_min": float(log_ret.min()),
        "return_max": float(log_ret.max()),
    }


def build_features(df: pd.DataFrame, horizon: int) -> pd.DataFrame:
    out = df.sort_values("time").reset_index(drop=True).copy()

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

    out["forward_log_ret"] = np.log(close.shift(-horizon)) - np.log(close)
    out["target_up"] = (out["forward_log_ret"] > 0).astype("Int64")

    out.loc[out["forward_log_ret"].isna(), "target_up"] = pd.NA

    return out


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Validate T-Bank candle CSV and build ML features."
    )
    parser.add_argument("csv", type=Path, help="input candle CSV")
    parser.add_argument(
        "--horizon",
        type=int,
        default=1,
        help="prediction horizon in candles (default: 1)",
    )
    parser.add_argument(
        "--report-only",
        action="store_true",
        help="validate and report without writing features",
    )
    args = parser.parse_args()

    df = load_candles(args.csv)

    issues, warnings = validate(df)

    print(f"File: {args.csv}")
    if issues:
        print("\nIssues found:")
        for issue in issues:
            print(f"  - {issue}")
    else:
        print("\nIssues found: none")

    if warnings:
        print("\nWarnings (not fatal):")
        for warning in warnings:
            print(f"  - {warning}")

    if df.empty:
        return 1

    stats = describe(df)
    print("\nDataset:")
    for key, value in stats.items():
        print(f"  {key:18} {value}")

    if args.report_only:
        return 0 if not issues else 1

    features = build_features(df, args.horizon)

    label = features["target_up"].dropna()
    if len(label):
        print(
            f"\nLabel balance (target_up, horizon={args.horizon}): "
            f"up={float(label.mean()):.3f}, "
            f"down={1.0 - float(label.mean()):.3f}"
        )

    ready = features.dropna(subset=["log_ret", "volume_ratio"])
    ready = ready.dropna(subset=["forward_log_ret"])

    out_path = args.csv.with_name(args.csv.stem + "_features.csv")
    ready.to_csv(out_path, index=False)

    print(f"\nFeature rows: {len(ready)}")
    print(f"Output:       {out_path}")

    return 0 if not issues else 1


if __name__ == "__main__":
    sys.exit(main())
