# Code signing policy

> **Status: no Afino file is signed yet.** Afino intends to apply to the SignPath Foundation. This page describes how signing will work if the project is accepted.

If accepted: free code signing provided by [SignPath.io](https://about.signpath.io/), certificate by [SignPath Foundation](https://signpath.org/). The foundation will then appear in Windows as the publisher.

## What gets signed

Only files built from this repository: `motor.dll` (audio engine), `afino.exe` (tray app), `afino-janela.exe` (window) and the installer. They all carry the product name "Afino" and the version set in `CMakeLists.txt`.

The installer also carries unmodified files of the Windows App SDK. Microsoft builds and signs them, and Afino does not sign them again.

## How a release is built

1. A release starts from a `vX.Y.Z` tag on `main`.
2. GitHub Actions builds and tests it from the source, with the workflow in `.github/workflows/installer.yml`.
3. An approver checks the tag and the build, and approves each signing request by hand.

Builds made on someone's own computer are never signed.

## Team

| Role | Who |
| --- | --- |
| Authors | [vander-furtuna](https://github.com/vander-furtuna) |
| Reviewers | [vander-furtuna](https://github.com/vander-furtuna) |
| Approvers | [vander-furtuna](https://github.com/vander-furtuna) |

Changes from anyone else are reviewed by a team member before they are merged. Every member must use multi-factor authentication on GitHub and SignPath.

## Privacy

Afino's own code does not access the internet. It has no account, no telemetry and no update check. Settings and presets stay on the computer, in `%APPDATA%\Afino`.

The window uses the Windows App SDK, by Microsoft. [Microsoft says](https://github.com/microsoft/WindowsAppSDK#data-collection) that project collects usage data. Afino does not control or receive that data. See the [Microsoft privacy statement](https://privacy.microsoft.com).

## Changes to the system

The installer shows what it changes before it starts. It attaches the audio engine to the outputs the person picks and, if it is off, turns on `DisableProtectedAudioDG`. This Windows setting applies to the whole computer, and apps with protected audio may lose sound while it is on.

To remove Afino, use Windows Settings, Apps. The uninstaller puts back the previous settings, and leaves `DisableProtectedAudioDG` on only if it was already on or another audio effect needs it.

## Report a problem

To report a signed file that looks wrong, follow [SECURITY.md](SECURITY.md).
