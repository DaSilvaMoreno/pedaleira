<img src="Resources/icone-app.png" width="120" align="right" alt="Ícone da Pedaleira">

# Pedaleira

Pedaleira de efeitos para guitarra, baixo e violão, gratuita e de código aberto. Funciona como programa no
Windows, aplicativo no Android e plugin VST3.

*Free and open source multi-effects app for guitar, bass and acoustic guitar (Windows, Android, VST3). Interface in
Brazilian Portuguese.*

## O que tem

- 48 pedais: drives, amplificadores e caixas, modulação, delay, reverb, dinâmica, equalização e afinação
- Afinador, looper, metrônomo, bateria com 11 ritmos e gravação em WAV
- Presets prontos para guitarra, baixo e violão, e repertório para o show
- Carrega os seus próprios IRs de caixa (WAV, AIFF, FLAC ou ZIP)
- Faixa de fundo com repetição de trecho e velocidade de 50 a 100% sem mudar o tom
- Controle por pedal MIDI, por cabo ou Bluetooth

## Situação

| Plataforma | Situação |
|---|---|
| Windows (programa) | Compila e abre. Falta testar mais com interfaces de áudio e ASIO |
| VST3 (Windows) | Testado com o pluginval (nível 10) e no REAPER |
| Mac (programa) | Compila e abre no macOS 13 (Intel). Em teste. VST3/AU não configurados |
| Android | Funciona. O atraso do som depende do aparelho e da interface USB |
| iPhone | Compila e abre no iOS 27 (iPhone 13). Em teste; o .ipa vai sem assinatura, para instalar com o Sideloadly |

**Atenção:** o app abre no MUDO. Comece com o volume baixo e, no celular, use fone de ouvido.

## Compilar

Precisa da [JUCE](https://github.com/juce-framework/JUCE) 9.0.7 numa pasta ao lado desta:

```
alguma-pasta/
  _sdk/JUCE/
  pedaleira/
```

1. Abra `Pedaleira.jucer` no Projucer e salve, para gerar a pasta `Builds`. O plugin é o `Plugin/PedaleiraVST3.jucer`.
2. Windows: abra `Builds/VisualStudio2022/Pedaleira.sln` no Visual Studio 2022 e compile em Release x64.
3. Android: rode `tools/icone/aplicar-icone.ps1` e depois `gradlew assembleDebug` em `Builds/Android` (JDK 17 e NDK).
4. Mac: com o Xcode 15.1 ou mais novo, compile `Builds/MacOSX/Pedaleira.xcodeproj` em Release. Use a mesma interface
   na entrada e na saída: o atraso é menor. O "Cancelar retorno da interface" começa desligado no Mac.

## Organização

- `Source/dsp`: os efeitos, em C++ separado da tela
- `Source/engine`: motor de áudio, IRs, MIDI e faixa de fundo
- `Source/ui`: telas e desenho dos pedais
- `Plugin`: versão VST3
- `docs`: pesquisa dos efeitos e guia de testes

## Participar

Encontrou um problema ou tem uma ideia? Abra uma *issue*. Para mudar o código, mande um *pull request*. Os visuais são
originais: não use nomes, logotipos ou aparência de marcas. Só envie sons e IRs com licença que permita redistribuir.

## Licença

Copyright (C) 2026 DaSilvaMoreno. [GNU AGPLv3](LICENSE): você pode usar, estudar, modificar e distribuir. Se distribuir
uma versão modificada, o código dela também precisa ser aberto pela mesma licença.

Feito com a [JUCE](https://juce.com) (AGPLv3). Marcas citadas em `docs/pesquisa` pertencem aos seus donos e aparecem só
como referência técnica.
