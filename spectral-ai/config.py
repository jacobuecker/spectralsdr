"""
spectral-ai configuration.

Settings are loaded from environment variables or a config file.
Defaults are suitable for a local Ollama instance.
"""

from pydantic import BaseModel


class Config(BaseModel):
    # LLM backend selection: "ollama" for local inference, "claude" for Anthropic API
    llm_backend: str = "ollama"

    # Ollama settings — used when llm_backend = "ollama"
    ollama_url: str = "http://localhost:11434"
    ollama_model: str = "mistral"

    # Claude API settings — used when llm_backend = "claude"
    claude_api_key: str = ""
    claude_model: str = "claude-sonnet-4-20250514"


# Module-level singleton; replace with env/file loading in future
_config = Config()


def get_config() -> Config:
    return _config
