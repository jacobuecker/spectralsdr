"""
IQ data normalization and snapshot extraction for the modulation classifier.
"""

import numpy as np


def normalize_iq(iq: np.ndarray) -> np.ndarray:
    """
    Normalize IQ samples to [-1, 1] by dividing by the peak absolute value.

    Args:
        iq: shape (2, N) — row 0 is I, row 1 is Q

    Returns:
        Normalized array of same shape. Returns iq unchanged for silent frames
        (peak < 1e-10) to avoid division by zero.
    """
    max_val = np.max(np.abs(iq))
    if max_val < 1e-10:
        return iq
    return iq / max_val


def extract_snapshot(iq: np.ndarray, snapshot_len: int = 128) -> np.ndarray:
    """
    Extract a centered window of `snapshot_len` samples from a longer IQ buffer.

    Args:
        iq: shape (2, N)
        snapshot_len: desired output length (default 128 for the CNN input)

    Returns:
        shape (2, snapshot_len). Zero-padded if the input is shorter.
    """
    n = iq.shape[1]
    if n >= snapshot_len:
        start = (n - snapshot_len) // 2
        return iq[:, start : start + snapshot_len]
    else:
        padded = np.zeros((2, snapshot_len), dtype=np.float32)
        padded[:, :n] = iq
        return padded
