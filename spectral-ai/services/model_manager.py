"""
Singleton that owns the ModulationCNN model and exposes thread-safe inference.
"""

from pathlib import Path

import numpy as np
import torch
import torch.nn as nn


# ---------------------------------------------------------------------------
# Class labels — RadioML 2018.01A ordering
# ---------------------------------------------------------------------------
MODULATION_CLASSES = [
    'OOK', '4ASK', '8ASK', 'BPSK', 'QPSK', '8PSK', '16PSK', '32PSK',
    '16APSK', '32APSK', '64APSK', '128APSK', '16QAM', '32QAM', '64QAM',
    '128QAM', '256QAM', 'AM-SSB-WC', 'AM-SSB-SC', 'AM-DSB-WC', 'AM-DSB-SC',
    'FM', 'GMSK', 'OQPSK',
]


# ---------------------------------------------------------------------------
# Model architecture
# ---------------------------------------------------------------------------
class ModulationCNN(nn.Module):
    """
    Lightweight 1D CNN for automatic modulation classification.
    Designed for RadioML 2018.01A: 24 modulation classes.
    Input: (batch, 2, 128) — I and Q channels, 128 samples.
    """

    def __init__(self, num_classes: int = 24):
        super().__init__()
        self.features = nn.Sequential(
            nn.Conv1d(2,   64,  kernel_size=3, padding=1), nn.ReLU(), nn.BatchNorm1d(64),
            nn.Conv1d(64,  64,  kernel_size=3, padding=1), nn.ReLU(), nn.BatchNorm1d(64),
            nn.MaxPool1d(2),

            nn.Conv1d(64,  128, kernel_size=3, padding=1), nn.ReLU(), nn.BatchNorm1d(128),
            nn.Conv1d(128, 128, kernel_size=3, padding=1), nn.ReLU(), nn.BatchNorm1d(128),
            nn.MaxPool1d(2),

            nn.Conv1d(128, 256, kernel_size=3, padding=1), nn.ReLU(), nn.BatchNorm1d(256),
            nn.Conv1d(256, 256, kernel_size=3, padding=1), nn.ReLU(), nn.BatchNorm1d(256),
            nn.AdaptiveAvgPool1d(1),
        )
        self.classifier = nn.Sequential(
            nn.Flatten(),
            nn.Linear(256, 128), nn.ReLU(), nn.Dropout(0.5),
            nn.Linear(128, num_classes),
        )

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        return self.classifier(self.features(x))


# ---------------------------------------------------------------------------
# Singleton model manager
# ---------------------------------------------------------------------------
class ModelManager:
    _instance: 'ModelManager | None' = None

    @classmethod
    def get(cls) -> 'ModelManager':
        if cls._instance is None:
            cls._instance = cls()
        return cls._instance

    def __init__(self) -> None:
        self.device = torch.device('cuda' if torch.cuda.is_available() else 'cpu')
        self.model: ModulationCNN | None = None
        self.ready = False
        self._load()

    def _load(self) -> None:
        weights_path = Path(__file__).parent.parent / 'models' / 'modulation_cnn.pth'
        if not weights_path.exists():
            print(f'[WARN] Model weights not found at {weights_path}')
            print('[WARN] Run: python -m services.download_model')
            return

        self.model = ModulationCNN(num_classes=len(MODULATION_CLASSES))
        self.model.load_state_dict(
            torch.load(weights_path, map_location=self.device, weights_only=True)
        )
        self.model.eval()
        self.model.to(self.device)
        self.ready = True
        print(f'[INFO] Classifier loaded on {self.device}')

    def classify(self, iq_snapshot: np.ndarray) -> dict:
        """
        Classify a single IQ snapshot.

        Args:
            iq_snapshot: shape (2, 128), dtype float32, values in [-1, 1]

        Returns:
            dict: modulation, confidence (0–1), top3 list, optional error key
        """
        if not self.ready or self.model is None:
            return {
                'modulation': 'unknown',
                'confidence': 0.0,
                'top3': [],
                'error': 'model_not_loaded',
            }

        tensor = (
            torch.tensor(iq_snapshot, dtype=torch.float32)
            .unsqueeze(0)
            .to(self.device)
        )
        with torch.no_grad():
            logits = self.model(tensor)
            probs  = torch.softmax(logits, dim=1)[0].cpu().numpy()

        top3_idx = np.argsort(probs)[-3:][::-1]
        return {
            'modulation': MODULATION_CLASSES[top3_idx[0]],
            'confidence': float(probs[top3_idx[0]]),
            'top3': [
                {'modulation': MODULATION_CLASSES[i], 'confidence': float(probs[i])}
                for i in top3_idx
            ],
        }
