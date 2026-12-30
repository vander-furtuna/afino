# Afino

A light, native, open source sound equalizer for Windows 11. [Leia em português](README.md).

> [!WARNING]
> Afino is under development and has no version ready for daily use yet.

- **All system sound:** the engine runs inside the Windows audio service, with no driver and no virtual sound card.
- **From beginner to advanced:** 26 presets and, in the engine, up to 20 adjustable bands.
- **Clean removal:** uninstalling puts the registry back as it was.

The audio engine is done, the tray app and the installer are in progress, and the WinUI 3 window has its simple mode.

## Build

With Visual Studio 2022 or newer, the **Desktop development with C++** workload and PowerShell 7:

```powershell
./scripts/build.ps1
```

## Contributing

Code, file names, branches, commits and pull request titles are in English. App texts and guides are in Portuguese, and issues are welcome in either language.

- **Architecture:** dependencies point inwards, from the programs to `src/windows`, `src/application` and `src/core`. The last two never include `windows.h`.
- **Tests:** unit and integration tests use Catch2, and the sound is checked against SciPy. None of them installs anything.
- **Git Flow:** branch from `develop` as `feature/<name>` and use Conventional Commits.

The full guide is in [CONTRIBUTING.md](CONTRIBUTING.md), in Portuguese. Report security problems as described in [SECURITY.md](SECURITY.md). See also the [Code signing policy](CODE_SIGNING_POLICY.md).

## License

[Apache 2.0](LICENSE). Credits are in [NOTICE](NOTICE). The installer also carries parts of the Windows App SDK, by Microsoft, under their own license.
