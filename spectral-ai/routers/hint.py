from fastapi import APIRouter, HTTPException
from fastapi.responses import StreamingResponse
from pydantic import BaseModel
from services.llm_client import stream_hint
from services.prompt_builder import build_signal_hint_prompt, SYSTEM_PROMPT

router = APIRouter()


class HintRequest(BaseModel):
    modulation:     str
    confidence:     float
    center_freq_hz: float
    bandwidth_hz:   float | None = None
    sample_rate_hz: float | None = None
    top3:           list[dict] | None = None
    user_question:  str | None = None


class HintResponse(BaseModel):
    hint:   str
    source: str


@router.post('/hint', response_model=HintResponse)
async def get_hint(payload: HintRequest) -> HintResponse:
    """Return a complete LLM-generated signal hint (non-streaming, buffers full response)."""
    user_prompt = build_signal_hint_prompt(
        modulation=payload.modulation,
        confidence=payload.confidence,
        center_freq_hz=payload.center_freq_hz,
        bandwidth_hz=payload.bandwidth_hz,
        sample_rate_hz=payload.sample_rate_hz,
        top3=payload.top3,
        user_question=payload.user_question,
    )

    try:
        chunks: list[str] = []
        async for chunk in stream_hint(SYSTEM_PROMPT, user_prompt):
            chunks.append(chunk)
        hint_text = "".join(chunks)
    except Exception as e:
        raise HTTPException(status_code=502, detail=f"LLM backend error: {str(e)}")

    from config import get_config
    source = get_config().llm_backend

    from services.persistence import hint_log_store
    hint_log_store.append({
        'freq_hz': payload.center_freq_hz,
        'modulation': payload.modulation,
        'hint': hint_text,
        'source': source,
        'user_question': payload.user_question,
    })

    return HintResponse(hint=hint_text, source=source)


@router.post('/hint/stream')
async def get_hint_stream(payload: HintRequest):
    """
    Server-Sent Events stream of the LLM response.
    Used by the frontend when calling the sidecar directly over HTTP
    rather than via the spectrald WebSocket bridge.
    """
    user_prompt = build_signal_hint_prompt(
        modulation=payload.modulation,
        confidence=payload.confidence,
        center_freq_hz=payload.center_freq_hz,
        bandwidth_hz=payload.bandwidth_hz,
        sample_rate_hz=payload.sample_rate_hz,
        top3=payload.top3,
        user_question=payload.user_question,
    )

    async def event_stream():
        try:
            async for chunk in stream_hint(SYSTEM_PROMPT, user_prompt):
                escaped = chunk.replace("\n", "\\n")
                yield f"data: {escaped}\n\n"
        except Exception as e:
            yield f"data: [ERROR: {str(e)}]\n\n"
        yield "data: [DONE]\n\n"

    return StreamingResponse(
        event_stream(),
        media_type="text/event-stream",
        headers={"Cache-Control": "no-cache", "Access-Control-Allow-Origin": "*"},
    )
