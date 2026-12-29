# Banner

Historical archive of Banner, a native Windows desktop information banner application.

**Version 0.0.5** (original release label: BannerV5).

## Layout

- `src/Banner.cpp`: primary original C++ source for this release.
- `src/variants/`: any additional historical source variants for the checked-out release.
- `dist/windows/`: original prebuilt Windows executables, when present.
- `docs/`: available original instructions and the source-to-archive manifest.

## Release history

- 0.0.1 — original BannerV1.
- 0.0.2 — original BannerV2.
- 0.0.3 — original BannerV3.
- 0.0.4 — original BannerV4.
- 0.0.5 — original BannerV5.

Version labels have been normalized to x.x.x in Git; original file contents and embedded version strings have not been modified. The manifest records original paths, normalized release, archived paths, SHA-256 digests and lengths. Identical duplicate files within a release share one archive path. Previous release contents are retained in Git history, not copied alongside the current source. No archived application was executed or rebuilt.

The two different BannerV4 archives are both preserved in the 0.0.4 commit. Its primary source and packaged executables come from the nested BannerV4 collection; same-name non-identical files from the separate earlier BannerV4 directory are preserved under variants/earlier-v4. Unversioned accompanying source and instructions are included in 0.0.4 as historical references, not represented as a separately released build.
