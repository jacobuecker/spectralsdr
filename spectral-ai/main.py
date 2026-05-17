"""
spectral-ai — SpectralSDR AI sidecar service

FastAPI application exposing ML inference and LLM hint endpoints.
spectrald calls these over HTTP to augment real-time signal data with
AI-generated classification, anomaly scores, and human-readable hints.

Start with:
    uvicorn main:app --reload --port 8080
"""

import time
from contextlib import asynccontextmanager

from fastapi import FastAPI, HTTPException, Request
from fastapi.middleware.cors import CORSMiddleware

from routers import classify, anomaly, hint, storage, export
from services.model_manager import ModelManager

# Timeout budgets per endpoint (seconds)
_BUDGETS = {'/classify': 0.4, '/anomaly': 0.3, '/hint': 30.0}


@asynccontextmanager
async def lifespan(app: FastAPI):
    # Warm up model at startup so the first /classify request isn't slow.
    ModelManager.get()
    yield


app = FastAPI(
    title='SpectralSDR AI Sidecar',
    description=(
        'Signal classification, anomaly detection, and LLM hints '
        'for the SpectralSDR software-defined radio frontend.'
    ),
    version='1.0.0',
    lifespan=lifespan,
)

app.add_middleware(
    CORSMiddleware,
    allow_origins=['*'],
    allow_methods=['*'],
    allow_headers=['*'],
)


@app.middleware('http')
async def log_slow_requests(request: Request, call_next):
    start = time.time()
    response = await call_next(request)
    duration = time.time() - start
    budget = _BUDGETS.get(request.url.path)
    if budget is not None and duration > budget:
        print(f'[WARN] {request.url.path} took {duration:.2f}s (budget: {budget}s)')
    return response


app.include_router(classify.router)
app.include_router(anomaly.router)
app.include_router(hint.router)
app.include_router(storage.router)
app.include_router(export.router)


@app.get('/health')
async def health() -> dict:
    mgr = ModelManager.get()
    return {
        'status': 'ok',
        'version': '1.0.0',
        'model_ready': mgr.ready,
        'device': str(mgr.device),
    }


@app.get('/ready')
async def ready() -> dict:
    mgr = ModelManager.get()
    if not mgr.ready:
        raise HTTPException(status_code=503, detail='Model not ready')
    return {'status': 'ready'}
