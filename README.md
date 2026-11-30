# NEXUS ROBLOX — PS4 Homebrew Launcher

Projeto de launcher homebrew para PS4, compilado com OpenOrbis.

## Objetivo

Criar uma interface NEXUS simples para acessar o Roblox no PS4, com navegação pelo DualShock 4 e verificação do ambiente do console.

**O Roblox possui aplicativo oficial para PS4 e está disponível no Brasil.** A documentação oficial informa que ele pode ser instalado pela PlayStation Store. O NEXUS não substitui esse cliente: a integração pretendida é localizar/abrir a instalação oficial, quando o firmware e o ambiente homebrew permitirem.

Fonte oficial: https://en.help.roblox.com/hc/pt-br/articles/19816103303572-Perguntas-frequentes-do-PlayStation

## Estado atual

- O pipeline OpenOrbis/GitHub Actions já gerou um PKG com sucesso na execução #13.
- O PKG atual é uma base de validação: o ponto de entrada ainda não desenha a interface final na TV nem navega pelo controle.
- A integração de abertura do cliente oficial ainda não foi implementada nem testada no console.
- Compatibilidade depende do firmware, do desbloqueio instalado e da forma como o cliente Roblox está instalado.

## Compilação automática

1. Abra **Actions** no GitHub.
2. Execute **Build NEXUS ROBLOX PKG** em **Run workflow**, ou envie um commit.
3. Quando a execução terminar com sucesso, baixe o artefato **NEXUS-ROBLOX-PKG**.

## Firmware e instalação

Consulte **Configurações > Sistema > Informações do sistema** e anote a versão do software do sistema. Não atualize o console para tentar corrigir incompatibilidade. Testes e integração devem ser feitos para a versão real do console.

## Próximas etapas técnicas

1. Interface de TV via SceVideoOut.
2. Navegação e seleção via DualShock 4 usando ScePad.
3. Tela de diagnóstico com firmware e estado do controle.
4. Identificação do cliente oficial instalado e integração de inicialização compatível.
5. Compilar e testar cada etapa no console antes de chamar o launcher de funcional.

## Compilação local

Requisitos: Linux, Docker e Git.

```bash
git clone https://github.com/caiooshorts-cell/NEXUS-ROBLOX.git
cd NEXUS-ROBLOX
make
```

Para compilação local sem Docker, instale o OpenOrbis Toolchain e configure `OO_PS4_TOOLCHAIN` conforme a documentação oficial: https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain
