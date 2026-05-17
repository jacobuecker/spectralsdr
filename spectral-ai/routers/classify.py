from fastapi import APIRouter, HTTPException
from pydantic import BaseModel
import numpy as np

from services.model_manager import ModelManager
from services.preprocessor import normalize_iq, extract_snapshot

router = APIRouter()


class IQSnapshot(BaseModel):
    """IQ snapshot submitted by spectrald for modulation classification."""
    i_samples:      list[float]
    q_samples:      list[float]
    center_freq_hz: float
    sample_rate_hz: float


class ClassifyResponse(BaseModel):
    modulation:            str
    confidence:            float
    top3:                  list[dict]
    center_freq_hz:        float
    bandwidth_estimate_hz: float | None = None
    error:                 str | None   = None


@router.post('/classify', response_model=ClassifyResponse)
async def classify_signal(payload: IQSnapshot) -> ClassifyResponse:
    if len(payload.i_samples) != len(payload.q_samples):
        raise HTTPException(
            status_code=422,
            detail='I and Q sample arrays must be the same length',
        )
    if len(payload.i_samples) < 32:
        raise HTTPException(
            status_code=422,
            detail='At least 32 IQ samples required',
        )

    iq = np.array([payload.i_samples, payload.q_samples], dtype=np.float32)
    iq = extract_snapshot(normalize_iq(iq), snapshot_len=128)

    result = ModelManager.get().classify(iq)
    result['center_freq_hz'] = payload.center_freq_hz

    # Rough bandwidth estimate: 10% of sample rate.
    # A proper cyclostationary estimate is added in Prompt 7.
    result['bandwidth_estimate_hz'] = payload.sample_rate_hz * 0.1

    if result['confidence'] > 0.6:
        from services.persistence import signal_log_store
        signal_log_store.append({
            'freq_hz': payload.center_freq_hz,
            'modulation': result['modulation'],
            'confidence': result['confidence'],
            'bandwidth_hz': result.get('bandwidth_estimate_hz'),
            'sample_rate_hz': payload.sample_rate_hz,
        })

    return ClassifyResponse(**result)
