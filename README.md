# NEXUS STREMIO — cliente nativo de mídia para PS4

Projeto independente de homebrew para PS4, compilado com OpenOrbis. O repositório anteriormente usado no projeto NEXUS ROBLOX passa a ser dedicado ao NEXUS STREMIO.

O NEXUS STREMIO não é um aplicativo oficial da Stremio/Smart Code e não inclui conteúdo audiovisual. A proposta é criar um cliente nativo de sala de estar que aproveite o protocolo público de add-ons do Stremio e permita ao usuário configurar suas próprias fontes legítimas.

## Arquitetura definida

- Interface: aplicação nativa em C + SDL2, renderizada na saída de vídeo do PS4.
- Controle: DualShock 4 via eventos de joystick do SDL2.
- Catálogos e add-ons: integração futura com os endpoints HTTP/JSON do protocolo Stremio (manifest, catalog, meta, stream e subtitles).
- Reprodução: módulo nativo separado, a ser implementado e validado com os formatos e APIs de mídia disponíveis no PS4.
- Pacote: OpenOrbis Toolchain + GitHub Actions. O pipeline existente é mantido como ferramenta de compilação do PKG.

## Estado da primeira etapa

A primeira tela nativa está no código: menu lateral, cards de categorias, painel principal e navegação por setas, X, O e OPTIONS. Ela é a base visual/interativa; ainda não significa que catálogos, login, sincronização, add-ons ou reprodução estejam prontos.

## Etapas de desenvolvimento

1. Base nativa: inicialização SDL2, interface 1080p e navegação pelo DualShock 4.
2. Rede: inicialização de rede e HTTPS no PS4.
3. Protocolo Stremio: cadastrar URLs de add-ons, ler manifests e buscar catálogos/metadados.
4. Biblioteca: favoritos, histórico e continuar assistindo, com armazenamento local.
5. Player: testar reprodução de URLs HTTP/HLS suportadas pelo PS4, seleção de áudio e legendas.
6. Validação: instalar e testar cada etapa em hardware real; firmware, GoldHEN e bibliotecas disponíveis podem afetar a compatibilidade.

A documentação do protocolo de add-ons: https://github.com/Stremio/stremio-addon-sdk/blob/master/docs/protocol.md

O Stremio Web atual usa React, stremio-core compilado para WebAssembly e uma abstração própria de vídeo. Por isso, este projeto está sendo desenvolvido como cliente nativo, em vez de simplesmente empacotar um endereço de navegador: https://github.com/Stremio/stremio-web

## Compilação automática

1. Abra Actions no GitHub.
2. Execute Build NEXUS STREMIO PKG em Run workflow, ou envie um commit.
3. Quando terminar com sucesso, baixe o artefato NEXUS-STREMIO-PKG.

## Hardware de referência

- Console de teste informado: PS4 Fat.
- Firmware informado: 13.52.

A geração de um PKG não comprova, por si só, que o pacote inicia no console ou que o player reproduz streams. Essas etapas exigem teste real no PS4.

## Compilação local

Requisitos: Linux, Docker e Git.

    git clone https://github.com/caiooshorts-cell/NEXUS-ROBLOX.git
    cd NEXUS-ROBLOX
    make

Para compilação local sem Docker, instale o OpenOrbis Toolchain e configure OO_PS4_TOOLCHAIN conforme a documentação: https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain

## Licenças e marcas

NEXUS STREMIO é um projeto independente e não afiliado à Smart Code OOD. Stremio é uma marca de seus respectivos titulares. O código do projeto não distribui filmes, séries, canais, add-ons de terceiros nem DRM.
