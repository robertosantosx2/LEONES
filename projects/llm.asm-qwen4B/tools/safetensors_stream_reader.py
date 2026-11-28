"""Read-only, row-chunk Safetensors reader for the incremental ASMBIN exporter."""
from __future__ import annotations

import json
import mmap
from pathlib import Path
from typing import Iterator, Any

from safetensors_metadata_audit import (
    DTYPE_BYTES, MetadataError, _safe_shard_path, inspect_model,
    load_config, read_safetensors_header,
)

NUMPY_DTYPES = {"BF16": "<u2", "F16": "<f2", "F32": "<f4"}


class SafetensorsStreamReader:
    """Validate metadata once, then expose bounded row reads from read-only mmaps."""

    def __init__(self, model_dir: str | Path):
        self.root = Path(model_dir).resolve()
        self.report = inspect_model(self.root)
        self.config = load_config(self.root)
        index_path = self.root / "model.safetensors.index.json"
        if index_path.is_file():
            index = json.loads(index_path.read_text(encoding="utf-8"))
            weight_map = index["weight_map"]
            shard_names = sorted(set(weight_map.values()))
            shard_paths = [_safe_shard_path(self.root, name) for name in shard_names]
        else:
            shard_paths = [_safe_shard_path(self.root, "model.safetensors")]

        self.tensors: dict[str, dict[str, Any]] = {}
        self.shard_paths: dict[str, Path] = {}
        for shard in shard_paths:
            entries = read_safetensors_header(shard)
            for name, metadata in entries.items():
                if name in self.tensors:
                    raise MetadataError(f"duplicate tensor in stream index: {name}")
                self.tensors[name] = metadata
                self.shard_paths[name] = shard
        self._maps: dict[Path, mmap.mmap] = {}
        self._files: dict[Path, Any] = {}

    def __enter__(self) -> "SafetensorsStreamReader":
        return self

    def __exit__(self, exc_type, exc, tb) -> None:
        self.close()

    def close(self) -> None:
        # Outstanding F32 views keep their mmap alive until their last reference
        # is released. Never mask the caller's original exception with BufferError.
        for mapping in self._maps.values():
            try:
                mapping.close()
            except BufferError:
                pass
        self._maps.clear()
        for stream in self._files.values():
            stream.close()
        self._files.clear()

    def release_tensor(self, name: str) -> None:
        """Release a shard mapping; outstanding F32 views defer actual unmapping."""
        try:
            path = self.shard_paths[name]
        except KeyError as exc:
            raise MetadataError(f"tensor not found: {name}") from exc
        mapping = self._maps.pop(path, None)
        if mapping is not None:
            try:
                mapping.close()
            except BufferError:
                # A caller or exception traceback still owns a NumPy view.
                # Dropping our reference lets that view govern the mmap lifetime.
                pass
        stream = self._files.pop(path, None)
        if stream is not None:
            stream.close()

    def _mapping(self, path: Path) -> mmap.mmap:
        if path not in self._maps:
            stream = path.open("rb")
            mapping = mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ)
            self._files[path] = stream
            self._maps[path] = mapping
        return self._maps[path]

    def tensor_info(self, name: str) -> dict[str, Any]:
        try:
            return dict(self.tensors[name])
        except KeyError as exc:
            raise MetadataError(f"tensor not found: {name}") from exc

    def iter_rows(
        self, name: str, chunk_rows: int = 64
    ) -> Iterator[Any]:
        """Yield FP32 [chunk_rows, K] arrays; F32 chunks are zero-copy mmap views."""
        import numpy as np

        if isinstance(chunk_rows, bool) or not isinstance(chunk_rows, int) or chunk_rows <= 0:
            raise MetadataError("chunk_rows must be a positive integer")
        meta = self.tensor_info(name)
        shape = meta["shape"]
        if len(shape) != 2:
            raise MetadataError(f"{name}: row iteration requires a rank-2 tensor")
        dtype = meta["dtype"]
        if dtype not in NUMPY_DTYPES:
            raise MetadataError(f"{name}: unsupported streaming dtype {dtype}")
        rows, columns = shape
        row_bytes = columns * DTYPE_BYTES[dtype]
        data_start = meta["data_start"] + meta["data_offsets"][0]
        mapping = self._mapping(self.shard_paths[name])
        for first in range(0, rows, chunk_rows):
            count_rows = min(chunk_rows, rows - first)
            count = count_rows * columns
            offset = data_start + first * row_bytes
            source = np.frombuffer(mapping, dtype=NUMPY_DTYPES[dtype], count=count, offset=offset)
            if dtype == "BF16":
                values = (source.astype(np.uint32) << 16).view(np.float32)
            elif dtype == "F16":
                values = source.astype(np.float32)
            else:
                values = source.view(np.float32)
            yield values.reshape(count_rows, columns)

    def read_vector_f32(self, name: str):
        """Read a small 1-D norm vector and return an owned FP32 array."""
        import numpy as np

        meta = self.tensor_info(name)
        if len(meta["shape"]) != 1:
            raise MetadataError(f"{name}: expected a rank-1 vector")
        dtype = meta["dtype"]
        if dtype not in NUMPY_DTYPES:
            raise MetadataError(f"{name}: unsupported streaming dtype {dtype}")
        count = meta["shape"][0]
        offset = meta["data_start"] + meta["data_offsets"][0]
        mapping = self._mapping(self.shard_paths[name])
        source = np.frombuffer(mapping, dtype=NUMPY_DTYPES[dtype], count=count, offset=offset)
        if dtype == "BF16":
            return (source.astype(np.uint32) << 16).view(np.float32).copy()
        return source.astype(np.float32, copy=True)
