# Swell Bass Character

Plugin audio (VST3 / AU / Standalone) de Swell Audio qui donne du caractère aux 808, bass lines et plucks.

- 4 modes : Punchy, Warm, Deep (sous-octave), Phased (largeur)
- 13 presets (808, Bass Line, Pluck)
- Mode AUTO : écoute la basse et propose un réglage
- Interface redimensionnable, licence swell-audio.fr

## Compiler (macOS)

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j8
```

JUCE 8.0.4 et Monocypher sont téléchargés automatiquement.
