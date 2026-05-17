"""
Model weights bootstrapper for SpectralSDR.

Usage:
    # With RadioML 2018.01A dataset:
    python -m services.download_model --dataset /path/to/GOLD_XYZ_OSC.0001_1024.hdf5

    # Without dataset (saves random placeholder weights so the service can start):
    python -m services.download_model
"""

import argparse
import sys
from pathlib import Path

import numpy as np
import torch
from torch.utils.data import DataLoader, TensorDataset

from services.model_manager import ModulationCNN, MODULATION_CLASSES

DATASET_INSTRUCTIONS = """
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
 SpectralSDR — Classifier Training Data
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━

To train the modulation classifier you need the RadioML 2018.01A dataset.

  Download: https://www.deepsig.ai/datasets
  File:     GOLD_XYZ_OSC.0001_1024.hdf5  (~20 GB)

Once downloaded, run:

  python -m services.download_model --dataset /path/to/GOLD_XYZ_OSC.0001_1024.hdf5

━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
Random placeholder weights will be saved now so the service can start.
Predictions will be meaningless until real weights are trained.
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
"""


def train(dataset_path: Path, weights_path: Path) -> None:
    """Train ModulationCNN on a 20% random subset of the RadioML dataset."""
    try:
        import h5py
        from tqdm import tqdm
    except ImportError:
        print('[ERROR] Missing dependencies. Run: pip install h5py tqdm')
        sys.exit(1)

    print(f'[INFO] Loading dataset from {dataset_path} ...')
    with h5py.File(dataset_path, 'r') as f:
        X = f['X'][:]   # (N, 1024, 2)
        Y = f['Y'][:]   # (N, 24) one-hot

    # 20% random subset for manageable training time
    n = len(X)
    idx = np.random.choice(n, n // 5, replace=False)
    X, Y = X[idx], Y[idx]

    # Reshape to (N, 2, 128): first 128 of 1024 samples, channels-first
    X = X[:, :128, :].transpose(0, 2, 1).astype(np.float32)
    labels = np.argmax(Y, axis=1)

    dataset = TensorDataset(
        torch.tensor(X),
        torch.tensor(labels, dtype=torch.long),
    )
    loader = DataLoader(dataset, batch_size=256, shuffle=True, num_workers=4)

    device   = torch.device('cuda' if torch.cuda.is_available() else 'cpu')
    model    = ModulationCNN(num_classes=len(MODULATION_CLASSES)).to(device)
    opt      = torch.optim.Adam(model.parameters(), lr=1e-3)
    loss_fn  = torch.nn.CrossEntropyLoss()

    print(f'[INFO] Training on {device} — {len(dataset):,} samples × 10 epochs')

    for epoch in range(10):
        model.train()
        total_loss = correct = total = 0
        for xb, yb in tqdm(loader, desc=f'Epoch {epoch + 1}/10'):
            xb, yb = xb.to(device), yb.to(device)
            opt.zero_grad()
            logits = model(xb)
            loss   = loss_fn(logits, yb)
            loss.backward()
            opt.step()
            total_loss += loss.item()
            correct    += (logits.argmax(1) == yb).sum().item()
            total      += len(yb)
        print(f'  loss={total_loss / len(loader):.4f}  acc={correct / total:.3f}')

    torch.save(model.state_dict(), weights_path)
    print(f'[INFO] Weights saved → {weights_path}')


def init_random(weights_path: Path) -> None:
    """Save random-initialized weights as a placeholder so the service starts."""
    model = ModulationCNN(num_classes=len(MODULATION_CLASSES))
    torch.save(model.state_dict(), weights_path)
    print(f'[WARN] Random placeholder weights saved → {weights_path}')
    print('[WARN] Predictions will be random until trained on real data.')


def main() -> None:
    parser = argparse.ArgumentParser(description='SpectralSDR model bootstrapper')
    parser.add_argument(
        '--dataset', type=Path, default=None,
        metavar='PATH',
        help='Path to GOLD_XYZ_OSC.0001_1024.hdf5 (RadioML 2018.01A)',
    )
    args = parser.parse_args()

    weights_path = Path(__file__).parent.parent / 'models' / 'modulation_cnn.pth'
    weights_path.parent.mkdir(parents=True, exist_ok=True)

    if weights_path.exists():
        print(f'[INFO] Weights already exist at {weights_path}')
        print('[INFO] Delete the file and re-run to retrain.')
        sys.exit(0)

    if args.dataset and args.dataset.exists():
        train(args.dataset, weights_path)
    else:
        if args.dataset:
            print(f'[WARN] Dataset not found at {args.dataset}')
        print(DATASET_INSTRUCTIONS)
        init_random(weights_path)


if __name__ == '__main__':
    main()
