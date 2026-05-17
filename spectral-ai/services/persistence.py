import json
import os
from pathlib import Path
from datetime import datetime
from threading import Lock

STORAGE_DIR = Path.home() / '.spectralsdr'


class JSONStore:
    """Thread-safe append-and-replace JSON file store."""

    def __init__(self, filename: str, max_records: int = 10000):
        self.path = STORAGE_DIR / filename
        self.max_records = max_records
        self._lock = Lock()
        STORAGE_DIR.mkdir(parents=True, exist_ok=True)
        if not self.path.exists():
            self._write([])

    def _read(self) -> list[dict]:
        try:
            return json.loads(self.path.read_text(encoding='utf-8'))
        except (json.JSONDecodeError, FileNotFoundError):
            return []

    def _write(self, records: list[dict]):
        self.path.write_text(
            json.dumps(records, indent=2, ensure_ascii=False),
            encoding='utf-8',
        )

    def append(self, record: dict) -> dict:
        with self._lock:
            records = self._read()
            if 'id' not in record:
                record['id'] = f"{datetime.utcnow().strftime('%Y%m%d%H%M%S%f')}"
            if 'created_at' not in record:
                record['created_at'] = datetime.utcnow().isoformat()
            records.append(record)
            if len(records) > self.max_records:
                records = records[-self.max_records:]
            self._write(records)
            return record

    def get_all(self, limit: int = 500, offset: int = 0, reverse: bool = True) -> list[dict]:
        with self._lock:
            records = self._read()
            if reverse:
                records = list(reversed(records))
            return records[offset:offset + limit]

    def get_by_id(self, record_id: str) -> dict | None:
        with self._lock:
            return next((r for r in self._read() if r.get('id') == record_id), None)

    def update(self, record_id: str, updates: dict) -> dict | None:
        with self._lock:
            records = self._read()
            for r in records:
                if r.get('id') == record_id:
                    r.update(updates)
                    r['updated_at'] = datetime.utcnow().isoformat()
                    self._write(records)
                    return r
            return None

    def delete(self, record_id: str) -> bool:
        with self._lock:
            records = self._read()
            new_records = [r for r in records if r.get('id') != record_id]
            if len(new_records) == len(records):
                return False
            self._write(new_records)
            return True

    def clear(self):
        with self._lock:
            self._write([])


# Module-level stores — instantiated once, shared across requests
bookmarks_store  = JSONStore('bookmarks.json',   max_records=1000)
signal_log_store = JSONStore('signal_log.json',  max_records=10000)
anomaly_log_store = JSONStore('anomaly_log.json', max_records=5000)
hint_log_store   = JSONStore('hint_log.json',    max_records=500)
