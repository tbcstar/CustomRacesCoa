# Upstream sources

CoA64 is not a fork. It was seeded from snapshots of two projects; later changes from them are ported as
diffs (`git diff <old>..<new>` in the upstream, applied here with `git apply`), and the pins below are
updated in the same commit.

| Upstream | Location | Pinned commit |
|---|---|---|
| wowdecomp (3.3.5a 12340 decompilation) | `D:\DSH-source\wowdecomp` | `20f9120e` |
| ascension-extensions-reconstruction (Extensions.dll) | `D:\DSH-source\ascension-extensions-reconstruction` | `140e1c5` (firstoni-dev `main`; also carries the fork-only parity commits up to `1b9ebca`. Upstream HEAD is `c3a947e`; since this pin the only behaviour change left unported is the `AscCAFilter` post-rebuild full filter, `95404c4`) |
