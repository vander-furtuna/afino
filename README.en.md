# Afino

A light, native, open source sound equalizer for Windows 11. [Leia em português](README.md).

**[afino.vander.tec.br](https://afino.vander.tec.br)**: see it, try it with music in the browser and download it. In Portuguese for now.

> [!WARNING]
> **Beta version.** Afino works, but it has been tested on few computers and may have bugs. Create a restore point before installing and start with the volume low. The app itself is only in Portuguese for now.

<img alt="The Afino window in advanced mode, with the curve, the meters and the list of filters" src="docs/images/window-dark.png">

- **All system sound:** the engine runs inside the Windows audio service, with no driver and no virtual sound card.
- **From beginner to advanced:** 26 presets, simple bass and treble, 10 bands with sliders and up to 20 adjustable filters.
- **One setting for each output:** headphones and speakers keep different presets.
- **Works with other tools:** imports and exports filters in the Equalizer APO and AutoEq format.
- **Clean removal:** uninstalling gives Windows back its previous sound settings.

## Download

Get `Instalar.Afino.exe` from the [website](https://afino.vander.tec.br) or from [Releases](https://github.com/vander-furtuna/afino/releases). It needs Windows 11 on a 64-bit Intel or AMD processor, and administrator rights to install.

**Windows shows a warning when the installer opens,** because it is not signed yet. Make sure that you got it from the website or this page, then choose "More info" and "Run anyway". Each release lists the SHA-256 of the file.

## Before installing

- **The sound stops for a few seconds** when you install, update or remove Afino.
- **The installer may turn on `DisableProtectedAudioDG`,** a setting for the whole computer. While it is on, apps with protected audio may lose sound. Uninstalling puts it back, unless another audio effect depends on it.
- **Games with anti-cheat may refuse Afino.** Compatibility is not guaranteed.
- **Use one equalizer per output.** With Equalizer APO on the same output, both settings add up.

**To remove it:** Windows Settings, Apps, Afino. If the sound does not come back, restart the computer.

## Privacy

Afino's own code does not access the internet, and has no account or telemetry. Your settings stay in `%APPDATA%\Afino`. The window uses parts of the Windows App SDK, by Microsoft, which [says it collects usage data](https://github.com/microsoft/WindowsAppSDK#data-collection). Afino does not control or receive that data.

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

The full guide is in [CONTRIBUTING.md](CONTRIBUTING.md), in Portuguese. Report security problems as described in [SECURITY.md](SECURITY.md).

## License

[Apache 2.0](LICENSE), with credits in [NOTICE](NOTICE). The installer also carries parts of the Windows App SDK, by Microsoft, under its own license.
