from fastapi import APIRouter, HTTPException
from pydantic import BaseModel
from services.persistence import (bookmarks_store, signal_log_store,
                                   anomaly_log_store, hint_log_store)

router = APIRouter(prefix='/storage')


# ── Bookmark models ──────────────────────────────────────────────

class BookmarkCreate(BaseModel):
    label: str
    freq_hz: float
    gain_db: float | None = None
    note: str | None = None
    modulation: str | None = None
    color: str | None = None


class BookmarkUpdate(BaseModel):
    label: str | None = None
    note: str | None = None
    color: str | None = None


# ── Bookmark endpoints ───────────────────────────────────────────

@router.post('/bookmarks')
async def create_bookmark(bm: BookmarkCreate):
    return bookmarks_store.append(bm.model_dump())

@router.get('/bookmarks')
async def list_bookmarks(limit: int = 200, offset: int = 0):
    return bookmarks_store.get_all(limit=limit, offset=offset, reverse=False)

@router.put('/bookmarks/{bookmark_id}')
async def update_bookmark(bookmark_id: str, update: BookmarkUpdate):
    result = bookmarks_store.update(bookmark_id, update.model_dump(exclude_none=True))
    if not result:
        raise HTTPException(status_code=404, detail="Bookmark not found")
    return result

@router.delete('/bookmarks/{bookmark_id}')
async def delete_bookmark(bookmark_id: str):
    if not bookmarks_store.delete(bookmark_id):
        raise HTTPException(status_code=404, detail="Bookmark not found")
    return {"deleted": bookmark_id}


# ── Signal log endpoints ─────────────────────────────────────────

class SignalLogEntry(BaseModel):
    freq_hz: float
    modulation: str
    confidence: float
    bandwidth_hz: float | None = None
    duration_ms: int | None = None
    sample_rate_hz: float | None = None
    snr_estimate_db: float | None = None

@router.post('/signal-log')
async def log_signal(entry: SignalLogEntry):
    return signal_log_store.append(entry.model_dump())

@router.get('/signal-log')
async def get_signal_log(limit: int = 100, offset: int = 0):
    return signal_log_store.get_all(limit=limit, offset=offset)

@router.delete('/signal-log')
async def clear_signal_log():
    signal_log_store.clear()
    return {"status": "cleared"}


# ── Anomaly log endpoints ────────────────────────────────────────

class AnomalyLogEntry(BaseModel):
    anomaly_score: float
    event_type: str
    description: str
    center_freq_hz: float
    affected_freq_start_hz: float | None = None
    affected_freq_end_hz: float | None = None

@router.post('/anomaly-log')
async def log_anomaly(entry: AnomalyLogEntry):
    return anomaly_log_store.append(entry.model_dump())

@router.get('/anomaly-log')
async def get_anomaly_log(limit: int = 100, offset: int = 0):
    return anomaly_log_store.get_all(limit=limit, offset=offset)

@router.delete('/anomaly-log')
async def clear_anomaly_log():
    anomaly_log_store.clear()
    return {"status": "cleared"}


# ── Hint log endpoints ───────────────────────────────────────────

class HintLogEntry(BaseModel):
    freq_hz: float
    modulation: str
    hint: str
    source: str
    user_question: str | None = None

@router.post('/hint-log')
async def log_hint(entry: HintLogEntry):
    return hint_log_store.append(entry.model_dump())

@router.get('/hint-log')
async def get_hint_log(limit: int = 50, offset: int = 0):
    return hint_log_store.get_all(limit=limit, offset=offset)
