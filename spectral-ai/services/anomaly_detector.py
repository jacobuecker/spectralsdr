from __future__ import annotations

import numpy as np
from collections import deque
from dataclasses import dataclass
from threading import Lock
from typing import Optional


@dataclass
class AnomalyEvent:
    score: float
    is_anomaly: bool
    anomaly_bins: list
    description: str
    event_type: str  # 'new_signal' | 'signal_lost' | 'power_spike' | 'wideband' | 'normal'
    center_freq_hz: float
    affected_freq_start_hz: Optional[float] = None
    affected_freq_end_hz: Optional[float] = None


class RollingAnomalyDetector:
    """
    Per-bin rolling Gaussian anomaly detector using exponential moving statistics.
    Adapts to slow-changing environments without requiring training data.
    """

    def __init__(self,
                 alpha_mean: float = 0.02,
                 alpha_var: float = 0.02,
                 z_threshold: float = 4.0,
                 min_anomaly_bins: int = 5,
                 anomaly_score_threshold: float = 0.3,
                 warmup_frames: int = 100):

        self.alpha_mean = alpha_mean
        self.alpha_var = alpha_var
        self.z_threshold = z_threshold
        self.min_anomaly_bins = min_anomaly_bins
        self.anomaly_score_threshold = anomaly_score_threshold
        self.warmup_frames = warmup_frames

        self.mean: Optional[np.ndarray] = None
        self.var: Optional[np.ndarray] = None
        self.frame_count = 0
        self._lock = Lock()

        self._recent_scores: deque[float] = deque(maxlen=20)

    def _initialize(self, bins: np.ndarray):
        self.mean = bins.copy()
        self.var = np.full_like(bins, 25.0)  # initial variance = 5 dB std dev

    def update_and_score(self,
                         bins: np.ndarray,
                         center_freq_hz: float,
                         sample_rate_hz: float) -> AnomalyEvent:
        with self._lock:
            bins = np.asarray(bins, dtype=np.float32)

            if self.mean is None:
                self._initialize(bins)
                return AnomalyEvent(
                    score=0.0, is_anomaly=False, anomaly_bins=[],
                    description="Warming up baseline...",
                    event_type='normal', center_freq_hz=center_freq_hz
                )

            self.frame_count += 1

            # Compute Z-scores before updating baseline
            std = np.sqrt(self.var + 1e-8)
            z = np.abs(bins - self.mean) / std

            # Update EMA mean and variance
            self.mean = (1 - self.alpha_mean) * self.mean + self.alpha_mean * bins
            delta = bins - self.mean
            self.var = (1 - self.alpha_var) * self.var + self.alpha_var * (delta ** 2)

            if self.frame_count < self.warmup_frames:
                progress = self.frame_count / self.warmup_frames * 100
                return AnomalyEvent(
                    score=0.0, is_anomaly=False, anomaly_bins=[],
                    description=f"Building baseline... {progress:.0f}%",
                    event_type='normal', center_freq_hz=center_freq_hz
                )

            # Find anomalous bins
            anomaly_mask = z > self.z_threshold
            anomaly_bins = np.where(anomaly_mask)[0].tolist()

            if len(anomaly_bins) == 0:
                score = 0.0
            else:
                top_z = np.sort(z[anomaly_mask])[-min(20, len(anomaly_bins)):]
                score = float(np.clip(np.mean(top_z) / (self.z_threshold * 3), 0.0, 1.0))

            self._recent_scores.append(score)
            is_anomaly = (score >= self.anomaly_score_threshold and
                          len(anomaly_bins) >= self.min_anomaly_bins)

            event_type, description, freq_start, freq_end = self._classify_anomaly(
                bins, anomaly_bins, anomaly_mask, z,
                center_freq_hz, sample_rate_hz, score
            )

            return AnomalyEvent(
                score=score,
                is_anomaly=is_anomaly,
                anomaly_bins=anomaly_bins[:50],
                description=description,
                event_type=event_type,
                center_freq_hz=center_freq_hz,
                affected_freq_start_hz=freq_start,
                affected_freq_end_hz=freq_end
            )

    def _classify_anomaly(self, bins, anomaly_bins, anomaly_mask, z,
                           center_freq_hz, sample_rate_hz, score):
        n = len(bins)
        freq_start, freq_end = None, None

        if not anomaly_bins:
            return 'normal', 'No anomaly detected', None, None

        span = anomaly_bins[-1] - anomaly_bins[0]

        freq_start = center_freq_hz + (anomaly_bins[0] / n - 0.5) * sample_rate_hz
        freq_end = center_freq_hz + (anomaly_bins[-1] / n - 0.5) * sample_rate_hz

        if span < 50:  # narrowband: < 50 bins
            mean_delta = np.mean(bins[anomaly_bins] - self.mean[anomaly_bins])
            if mean_delta > 5.0:
                return 'new_signal', f'New signal detected at {freq_start / 1e6:.3f} MHz', freq_start, freq_end
            elif mean_delta < -5.0:
                return 'signal_lost', f'Signal lost at {freq_start / 1e6:.3f} MHz', freq_start, freq_end
            else:
                return 'power_spike', f'Power change at {freq_start / 1e6:.3f} MHz', freq_start, freq_end
        else:  # wideband anomaly
            return 'wideband', f'Wideband disturbance {freq_start / 1e6:.1f}–{freq_end / 1e6:.1f} MHz', freq_start, freq_end

    def reset(self):
        with self._lock:
            self.mean = None
            self.var = None
            self.frame_count = 0
            self._recent_scores.clear()


# Module-level singleton, keyed by center_freq_hz bucketed to 1 MHz
_detectors: dict[int, RollingAnomalyDetector] = {}


def get_detector(center_freq_hz: float) -> RollingAnomalyDetector:
    freq_key = int(center_freq_hz / 1e6)
    if freq_key not in _detectors:
        _detectors[freq_key] = RollingAnomalyDetector()
    return _detectors[freq_key]
