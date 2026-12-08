# Roblox VR com teclado e mouse

Projeto independente para experimentar o modo VR do Roblox no Windows, sem headset físico. O driver JobMouse apresenta ao SteamVR um headset e dois controles virtuais. O jogo aparece no monitor; o teclado e o mouse controlam a visão e as mãos.

**Experimental.** Não é um plugin de Roblox Studio. A compatibilidade depende da versão do Roblox, do SteamVR e da experiência. O projeto não é afiliado à Roblox nem à Valve.

## Requisitos

- Windows x64, Steam, SteamVR e Roblox Player.
- Visual Studio ou Build Tools com **Desenvolvimento para desktop com C++**, Windows SDK. CMake é opcional.
- Se a SteamVR estiver em outra biblioteca, defina `STEAMVR_PATH` como a pasta raiz do SteamVR antes de executar os scripts.

## Compilar e jogar

No terminal **x64 Native Tools Command Prompt for VS**, na raiz do repositório:

```bat
build.cmd
```

Se preferir CMake: `cmake -S . -B build -A x64` e `cmake --build build --config Release`.

A compilação cria `build\dist\JobMouseVR` (driver) e `build\dist\RobloxVR` (launcher). Esses diretórios precisam ficar lado a lado. Feche o Roblox e o SteamVR. No SteamVR, configure-o como runtime OpenXR se ainda não estiver selecionado ([guia oficial](https://en.help.roblox.com/hc/en-us/articles/208260046-Setting-up-VR-for-Roblox)). Depois execute:

```bat
build\dist\RobloxVR\JogarRobloxVR.exe PLACE_ID
```

Troque `PLACE_ID` pelo número após `/games/` na URL de uma experiência com suporte a VR. O launcher registra o driver, espera o headset e as mãos virtuais e abre a experiência. Se o SteamVR bloquear o complemento, confira **Configurações → Inicialização/Desligamento → Gerenciar complementos** e reinicie o SteamVR. Se o Roblox não entrar em VR, confira o modo VR nas configurações do jogo. O script só consegue alterar a opção se ela já existir no arquivo de configurações do Roblox; ele cria um backup antes de gravar.

## Controles

| Entrada | Ação |
| --- | --- |
| Mouse sem botões | Olhar |
| Mouse com botão esquerdo/direito pressionado | Mover a mão correspondente (ambos: as duas); roda ajusta profundidade |
| Shift + mouse com botão pressionado | Girar a mão; roda gira no próprio eixo |
| W A S D / Espaço | Locomoção / clique do trackpad direito (depende do jogo) |
| 1 / 2 | Selecionar mão esquerda / direita |
| E / Q | Alternar pegada / pegada enquanto pressionado |
| F / M | Botões de grip / menu da mão selecionada |
| C / Ctrl | Alternar agachamento / abaixar enquanto pressionado |
| Z / X | Girar a mão selecionada |
| Home / End | Orientar / recolher a mão selecionada |
| R / T | Virar 180° / recentralizar |
| F6 / F8 | Modo de precisão / pausar a captura |

## Voltar ao modo normal

Feche o jogo. Execute `build\dist\JobMouseVR\Desativar.cmd` e reinicie ou feche o SteamVR. Abra o jogo com `build\dist\RobloxVR\JogarNormal.cmd` ou desative o modo VR nas configurações do Roblox. O driver só transforma entradas em controles quando um jogo compatível está em primeiro plano.

## Código e contribuições

- `driver.cpp`: dispositivos virtuais, poses e mapeamento de teclado/mouse.
- `launcher.cpp`: inicialização do SteamVR, checagem dos dispositivos e abertura do Roblox.
- `ModoRoblox.ps1`: ajuste local de modo VR.
- `CMakeLists.txt`: compilação e montagem da estrutura que o SteamVR espera.

Faça um fork e abra um pull request. Inclua as versões de Windows, SteamVR e Roblox, o que você mudou e como testou. Ao abrir uma issue, não anexe arquivos com dados pessoais.

## Licença

O código do projeto usa [MIT](LICENSE). Os cabeçalhos do [OpenVR SDK](https://github.com/ValveSoftware/openvr) pertencem à Valve e seguem a [licença BSD de 3 cláusulas](LICENSE-OpenVR.txt).
