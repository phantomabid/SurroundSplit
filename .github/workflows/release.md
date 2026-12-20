name: Build & Release SurroundSplit

on:
  push:
    branches: [ main, master ]
    tags: [ 'v*' ]
  pull_request:
    branches: [ main, master ]
  workflow_dispatch:

jobs:
  build:
    runs-on: windows-latest
    permissions:
      contents: write

    steps:
      - name: Checkout repository
        uses: actions/checkout@v4

      - name: Compile x64 and x86 native binaries
        shell: pwsh
        run: |
          ./SurroundSplit.ps1 -Action BuildOnly
          Get-ChildItem ./bin | Select-Object Name, Length

      - name: Package Portable & Installer Release ZIP
        shell: pwsh
        run: |
          $stage = Join-Path $env:RUNNER_TEMP "SurroundSplit-Release"
          New-Item -ItemType Directory -Path (Join-Path $stage "bin") -Force | Out-Null
          New-Item -ItemType Directory -Path (Join-Path $stage "src") -Force | Out-Null

          Copy-Item ./bin/* -Destination (Join-Path $stage "bin") -Force
          Copy-Item ./src/* -Destination (Join-Path $stage "src") -Force
          foreach ($f in "SurroundSplit.ps1", "Install.bat", "Configure.bat", "Uninstall.bat", "config.default.ini", "README.md", "LICENSE") {
              Copy-Item ./$f -Destination (Join-Path $stage $f) -Force
          }

          New-Item -ItemType Directory -Path ./dist -Force | Out-Null
          Compress-Archive -Path "$stage/*" -DestinationPath ./dist/SurroundSplit-Win64.zip -Force

      - name: Upload CI Build Artifact
        uses: actions/upload-artifact@v4
        with:
          name: SurroundSplit-Win64
          path: ./dist/SurroundSplit-Win64.zip

      - name: Publish GitHub Release on Tag
        if: startsWith(github.ref, 'refs/tags/v')
        uses: softprops/action-gh-release@v2
        with:
          files: ./dist/SurroundSplit-Win64.zip
          generate_release_notes: true
