from __future__ import annotations

from fastapi import APIRouter
from pydantic import BaseModel
import numpy as np
from typing import Optional

from services.anomaly_detector import get_detector

router = APIRouter()


class AnomalyRequest(BaseModel):
    fft_bins: list[float]
    center_freq_hz: float
    sample_rate_hz: float


class AnomalyResponse(BaseModel):
    anomaly_score: float
    is_anomaly: bool
    event_type: str
    description: str
    affected_freq_start_hz: Optional[float] = None
    affected_freq_end_hz: Optional[float] = None
    anomaly_bin_count: int


@router.post('/anomaly', response_model=AnomalyResponse)
async def detect_anomaly(payload: AnomalyRequest):
    bins = np.array(payload.fft_bins, dtype=np.float32)
    detector = get_detector(payload.center_freq_hz)
    event = detector.update_and_score(bins, payload.center_freq_hz, payload.sample_rate_hz)

    return AnomalyResponse(
        anomaly_score=event.score,
        is_anomaly=event.is_anomaly,
        event_type=event.event_type,
        description=event.description,
        affected_freq_start_hz=event.affected_freq_start_hz,
        affected_freq_end_hz=event.affected_freq_end_hz,
        anomaly_bin_count=len(event.anomaly_bins)
    )


@router.post('/anomaly/reset')
async def reset_detector(center_freq_hz: float):
    """Reset the baseline for a given frequency. Call after retuning."""
    get_detector(center_freq_hz).reset()
    return {"status": "reset"}
