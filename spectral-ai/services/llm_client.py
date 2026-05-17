import httpx
import json
from typing import AsyncIterator
from config import get_config


async def stream_hint(system_prompt: str, user_prompt: str) -> AsyncIterator[str]:
    cfg = get_config()
    if cfg.llm_backend == "claude":
        async for chunk in _stream_claude(system_prompt, user_prompt, cfg):
            yield chunk
    else:
        async for chunk in _stream_ollama(system_prompt, user_prompt, cfg):
            yield chunk


async def _stream_ollama(system: str, user: str, cfg) -> AsyncIterator[str]:
    payload = {
        "model": cfg.ollama_model,
        "stream": True,
        "messages": [
            {"role": "system", "content": system},
            {"role": "user",   "content": user},
        ],
    }
    async with httpx.AsyncClient(timeout=60.0) as client:
        async with client.stream("POST", f"{cfg.ollama_url}/api/chat", json=payload) as resp:
            resp.raise_for_status()
            async for line in resp.aiter_lines():
                if not line.strip():
                    continue
                try:
                    data = json.loads(line)
                    chunk = data.get("message", {}).get("content", "")
                    if chunk:
                        yield chunk
                except json.JSONDecodeError:
                    continue


async def _stream_claude(system: str, user: str, cfg) -> AsyncIterator[str]:
    if not cfg.claude_api_key:
        yield "[Error: Claude API key not configured. Set claude_api_key in spectralsdr.conf]"
        return

    headers = {
        "x-api-key":         cfg.claude_api_key,
        "anthropic-version": "2023-06-01",
        "content-type":      "application/json",
    }
    payload = {
        "model":      cfg.claude_model,
        "max_tokens": 1024,
        "stream":     True,
        "system":     system,
        "messages":   [{"role": "user", "content": user}],
    }
    async with httpx.AsyncClient(timeout=60.0) as client:
        async with client.stream(
            "POST",
            "https://api.anthropic.com/v1/messages",
            headers=headers,
            json=payload,
        ) as resp:
            resp.raise_for_status()
            async for line in resp.aiter_lines():
                if not line.startswith("data:"):
                    continue
                raw = line[5:].strip()
                if raw == "[DONE]" or not raw:
                    continue
                try:
                    event = json.loads(raw)
                    if event.get("type") == "content_block_delta":
                        chunk = event.get("delta", {}).get("text", "")
                        if chunk:
                            yield chunk
                except json.JSONDecodeError:
                    continue
