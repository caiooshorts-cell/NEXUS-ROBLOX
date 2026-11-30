# NEXUS ROBLOX — PS4 Homebrew Launcher

Projeto inicial de um launcher homebrew para PS4, compilado com OpenOrbis.

## O que esta versão faz
- Gera um aplicativo homebrew em formato PKG.
- Inclui um ponto de partida para a interface NEXUS.
- Prepara a estrutura para navegação pelo DualShock 4.
- **Ainda não inicia o Roblox:** a integração com o aplicativo oficial depende de identificar o firmware e validar uma API/método de lançamento compatível.

O launcher não inclui nem modifica arquivos proprietários do Roblox, não contorna login e não substitui o cliente oficial. O objetivo é abrir o aplicativo oficial que já esteja instalado no console, quando houver um método compatível.

## Compilação automática
O workflow `.github/workflows/build.yml` constrói o OpenOrbis Toolchain v0.5.4 em um container baseado no Dockerfile oficial e executa `make`. O arquivo PKG é publicado como artefato do GitHub Actions.

1. Abra a aba **Actions**.
2. Se necessário, habilite workflows no repositório.
3. Execute **Build NEXUS ROBLOX PKG** em **Run workflow**, ou envie um novo commit.
4. Baixe o artefato `NEXUS-ROBLOX-PKG` na execução concluída.

## Compilação local
Requisitos: Linux, Docker e Git.

```bash
git clone https://github.com/caiooshorts-cell/NEXUS-ROBLOX.git
cd NEXUS-ROBLOX
make
```

Para compilação local sem Docker, instale o OpenOrbis Toolchain e configure `OO_PS4_TOOLCHAIN` conforme a documentação oficial: https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain

## Firmware e instalação
O firmware do console ainda não foi identificado. Antes de instalar, confira em **Configurações > Sistema > Informações do sistema**. Não atualize o console para tentar corrigir incompatibilidade. A instalação/execução depende do ambiente homebrew e da compatibilidade do firmware.

## Estado do projeto
Esta é uma base inicial de compilação. A interface gráfica completa, o suporte final ao controle e a integração de inicialização do Roblox serão desenvolvidos e testados em etapas posteriores.
