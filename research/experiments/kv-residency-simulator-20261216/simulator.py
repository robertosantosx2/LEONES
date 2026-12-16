"""Deterministic reference simulator for multi-instance KV residency policies.

This is a policy model, not an implementation of Strata's runtime or a reproduction
of CoRE/APP. Events are applied serially; interleaved instance events model ordering,
not thread-level concurrency.
"""
from __future__ import annotations

from collections import OrderedDict
from dataclasses import dataclass
from typing import Iterable


@dataclass(frozen=True)
class Block:
    key: str
    size_bytes: int
    prefix: str | None = None
    generation: int = 0


class ResidencySimulator:
    def __init__(self, *, instances: Iterable[str], vram_bytes: int,
                 host_bytes: int, policy: str = "lru") -> None:
        if vram_bytes <= 0 or host_bytes < 0:
            raise ValueError("capacities must be positive (host may be zero)")
        if policy not in {"lru", "coordinated_app"}:
            raise ValueError("policy must be 'lru' or 'coordinated_app'")
        names = tuple(instances)
        if not names or len(set(names)) != len(names):
            raise ValueError("instances must be non-empty and unique")
        self.vram_bytes = vram_bytes
        self.host_bytes = host_bytes
        self.policy = policy
        self.vram: dict[str, OrderedDict[str, Block]] = {
            name: OrderedDict() for name in names
        }
        self.host: OrderedDict[str, Block] = OrderedDict()
        self.stale: set[str] = set()
        self.metrics = {
            "local_hits": 0, "host_hits": 0, "misses": 0,
            "vram_evictions": 0, "host_evictions": 0,
            "duplicate_drops": 0, "stale_evictions": 0,
            "cancelled": 0, "oversize": 0,
        }
        self._validate()

    @staticmethod
    def _used(cache: OrderedDict[str, Block]) -> int:
        return sum(block.size_bytes for block in cache.values())

    def _used_vram(self, instance: str) -> int:
        return self._used(self.vram[instance])

    def _duplicate_elsewhere(self, instance: str, key: str) -> bool:
        return any(key in cache for name, cache in self.vram.items()
                   if name != instance)

    def _vram_victim(self, instance: str) -> str:
        cache = self.vram[instance]
        if self.policy == "lru":
            return next(iter(cache))
        # Prefer dropping a duplicate before spilling a unique block to host;
        # then prefer stale prefix generations; finally use LRU order.
        order = {key: i for i, key in enumerate(cache)}
        return min(
            cache,
            key=lambda key: (
                0 if self._duplicate_elsewhere(instance, key) else 1,
                0 if key in self.stale else 1,
                order[key],
            ),
        )

    def _host_victim(self) -> str:
        if self.policy == "lru":
            return next(iter(self.host))
        order = {key: i for i, key in enumerate(self.host)}
        return min(
            self.host,
            key=lambda key: (0 if key in self.stale else 1, order[key]),
        )

    def _insert_host(self, block: Block) -> None:
        if self.host_bytes == 0 or block.size_bytes > self.host_bytes:
            return
        if block.key in self.host:
            self.host.move_to_end(block.key)
            return
        while self._used(self.host) + block.size_bytes > self.host_bytes:
            victim = self._host_victim()
            self.host.pop(victim)
            self.metrics["host_evictions"] += 1
            if victim in self.stale:
                self.metrics["stale_evictions"] += 1
                self.stale.discard(victim)
        self.host[block.key] = block

    def _evict_vram(self, instance: str, incoming_bytes: int) -> None:
        cache = self.vram[instance]
        while cache and self._used_vram(instance) + incoming_bytes > self.vram_bytes:
            victim = self._vram_victim(instance)
            block = cache.pop(victim)
            self.metrics["vram_evictions"] += 1
            if victim in self.stale:
                self.metrics["stale_evictions"] += 1
                self.stale.discard(victim)
            if self.policy == "coordinated_app" and self._duplicate_elsewhere(instance, victim):
                self.metrics["duplicate_drops"] += 1
            else:
                self._insert_host(block)

    def access(self, instance: str, block: Block, *, cancelled: bool = False) -> str:
        if instance not in self.vram:
            raise KeyError(f"unknown instance: {instance}")
        if block.size_bytes <= 0:
            raise ValueError("block size must be positive")
        known_copies = [cache[block.key] for cache in [self.host, *self.vram.values()]
                        if block.key in cache]
        if any(existing.size_bytes != block.size_bytes for existing in known_copies):
            raise ValueError(f"inconsistent size for logical block {block.key}")
        if cancelled:
            self.metrics["cancelled"] += 1
            self._validate()
            return "cancelled"
        local = self.vram[instance]
        if block.key in local:
            local.move_to_end(block.key)
            self.metrics["local_hits"] += 1
            self._validate()
            return "local_hit"
        source = "host_hit" if block.key in self.host else "miss"
        if source == "host_hit":
            self.metrics["host_hits"] += 1
        else:
            self.metrics["misses"] += 1
        if block.size_bytes > self.vram_bytes:
            self.metrics["oversize"] += 1
            self._validate()
            return "oversize"
        self._evict_vram(instance, block.size_bytes)
        local[block.key] = block
        self._validate()
        return source

    def rewrite_prefix(self, prefix: str, new_generation: int) -> int:
        if new_generation < 0:
            raise ValueError("generation must be non-negative")
        marked = 0
        all_blocks = list(self.host.values())
        for cache in self.vram.values():
            all_blocks.extend(cache.values())
        for block in all_blocks:
            if block.prefix == prefix and block.generation < new_generation:
                if block.key not in self.stale:
                    self.stale.add(block.key)
                    marked += 1
        self._validate()
        return marked

    def snapshot(self) -> dict:
        return {
            "vram": {name: tuple(cache) for name, cache in self.vram.items()},
            "host": tuple(self.host),
            "stale": tuple(sorted(self.stale)),
            "metrics": dict(self.metrics),
            "vram_used": {name: self._used(cache) for name, cache in self.vram.items()},
            "host_used": self._used(self.host),
        }

    def _validate(self) -> None:
        for name, cache in self.vram.items():
            used = self._used(cache)
            if used > self.vram_bytes:
                raise AssertionError(f"VRAM capacity exceeded for {name}: {used}")
        host_used = self._used(self.host)
        if host_used > self.host_bytes:
            raise AssertionError(f"host capacity exceeded: {host_used}")
        # A host copy may coexist with a VRAM copy, but a logical key must
        # always describe the same immutable byte size in every tier.
        known: dict[str, int] = {}
        for cache in [self.host, *self.vram.values()]:
            for key, block in cache.items():
                previous = known.setdefault(key, block.size_bytes)
                if previous != block.size_bytes:
                    raise AssertionError(f"inconsistent size for logical block {key}")


def run_events(sim: ResidencySimulator, events: list[dict]) -> dict:
    """Run a deterministic event list and return the final snapshot."""
    for event in events:
        kind = event["kind"]
        if kind == "access":
            sim.access(event["instance"], event["block"],
                       cancelled=event.get("cancelled", False))
        elif kind == "rewrite":
            sim.rewrite_prefix(event["prefix"], event["generation"])
        else:
            raise ValueError(f"unsupported event kind: {kind}")
    return sim.snapshot()
