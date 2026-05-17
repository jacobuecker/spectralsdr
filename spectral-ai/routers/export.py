import csv
import io
import json
from fastapi import APIRouter, HTTPException
from fastapi.responses import StreamingResponse
from services.persistence import (bookmarks_store, signal_log_store,
                                   anomaly_log_store, hint_log_store)

router = APIRouter(prefix='/export')

STORES = {
    'bookmarks':   bookmarks_store,
    'signal-log':  signal_log_store,
    'anomaly-log': anomaly_log_store,
    'hint-log':    hint_log_store,
}


@router.get('/{store_name}/json')
async def export_json(store_name: str):
    if store_name not in STORES:
        raise HTTPException(status_code=404, detail=f"Unknown store: {store_name}")
    records = STORES[store_name].get_all(limit=100000)
    content = json.dumps(records, indent=2, ensure_ascii=False)
    return StreamingResponse(
        io.BytesIO(content.encode()),
        media_type='application/json',
        headers={'Content-Disposition': f'attachment; filename="spectralsdr_{store_name}.json"'},
    )


@router.get('/{store_name}/csv')
async def export_csv(store_name: str):
    if store_name not in STORES:
        raise HTTPException(status_code=404, detail=f"Unknown store: {store_name}")
    records = STORES[store_name].get_all(limit=100000)
    if not records:
        return StreamingResponse(
            io.BytesIO(b''),
            media_type='text/csv',
            headers={'Content-Disposition': f'attachment; filename="spectralsdr_{store_name}.csv"'},
        )

    buf = io.StringIO()
    writer = csv.DictWriter(buf, fieldnames=records[0].keys())
    writer.writeheader()
    writer.writerows(records)

    return StreamingResponse(
        io.BytesIO(buf.getvalue().encode()),
        media_type='text/csv',
        headers={'Content-Disposition': f'attachment; filename="spectralsdr_{store_name}.csv"'},
    )
