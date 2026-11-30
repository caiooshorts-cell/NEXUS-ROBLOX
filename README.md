# NEXUS STREMIO — cliente nativo de mídia para PS4

Projeto independente de homebrew para PS4, compilado com OpenOrbis. O repositório anteriormente usado no projeto NEXUS ROBLOX passa a ser dedicado ao NEXUS STREMIO.

O NEXUS STREMIO não é um aplicativo oficial da Stremio/Smart Code e não inclui conteúdo audiovisual. A proposta é criar um cliente nativo de sala de estar que aproveite o protocolo público de add-ons do Stremio e permita ao usuário configurar suas próprias fontes legítimas.

## Arquitetura

- Interface: aplicação nativa em C + SDL2, renderizada na saída de vídeo do PS4.
- Controle: DualShock 4 via eventos de joystick do SDL2.
- Login: vinculação oficial da conta Stremio por código/QR, usando link.stremio.com.
- Conta e add-ons: troca do token temporário de vinculação por uma chave de sessão via loginWithToken, seguida de addonCollectionGet.
- Segurança local: o QR contém somente a URL de vinculação; a senha não é solicitada nem exibida. A chave de sessão é gravada em /data/nexus_stremio_auth.key com permissões restritas. A coleção recebida é gravada em /data/nexus_stremio_addons.json.
- Reprodução: módulo nativo separado, a ser implementado e validado com os formatos e APIs de mídia disponíveis no PS4.
- Pacote: OpenOrbis Toolchain + GitHub Actions. O pipeline existente é mantido como ferramenta de compilação do PKG.

## Login por QR e add-ons

1. No NEXUS STREMIO, selecione ADDONS e pressione X.
2. O app pede um código temporário ao serviço oficial de vinculação do Stremio e gera o QR localmente a partir da URL retornada.
3. Escaneie o QR com o celular e autorize a vinculação da conta.
4. O PS4 consulta a confirmação; após a autorização, troca o token temporário por uma chave de sessão.
5. O app solicita a coleção de add-ons da conta e salva uma cópia local em /data/nexus_stremio_addons.json.

O app consulta a autorização a cada três segundos e encerra a tentativa depois de cinco minutos. OPTIONS gera um novo código; O / CÍRCULO volta ao início.

Endpoints implementados com base no protocolo oficial:
- GET https://link.stremio.com/api/v2/create?type=Create
- GET https://link.stremio.com/api/v2/read?type=Read&code=...
- POST https://api.strem.io/api/loginWithToken
- POST https://api.strem.io/api/addonCollectionGet

O serviço de rede usa as bibliotecas de rede/HTTPS do SDK OpenOrbis e não instala um callback que aceite certificados TLS inválidos.

## Estado da implementação

- [x] Interface nativa inicial em 1080p
- [x] Navegação inicial com DualShock 4
- [x] Solicitação de código oficial de vinculação
- [x] Geração e exibição do QR
- [x] Consulta periódica da autorização
- [x] Troca do token de vínculo por chave de sessão
- [x] Download e armazenamento local da coleção de add-ons
- [x] Persistência local da chave de sessão
- [ ] Teste de autenticação real no PS4 Fat / firmware 13.52
- [ ] Renderização dos catálogos e metadados de cada add-on na interface
- [ ] Player de vídeo, faixas de áudio e legendas

A implementação está no código, mas a autenticação real depende de teste em hardware com conexão de rede e de confirmação do serviço Stremio. Uma compilação bem-sucedida não prova que a autorização ou a sincronização funcionam no console.

## Compilação automática

1. Abra Actions no GitHub.
2. Execute Build NEXUS STREMIO PKG em Run workflow, ou envie um commit.
3. Quando terminar com sucesso, baixe o artefato NEXUS-STREMIO-PKG.

## Hardware de referência

- Console de teste informado: PS4 Fat.
- Firmware informado: 13.52.

## Compilação local

Requisitos: Linux, Docker e Git.

    git clone https://github.com/caiooshorts-cell/NEXUS-ROBLOX.git
    cd NEXUS-ROBLOX
    make

Para compilação local sem Docker, instale o OpenOrbis Toolchain e configure OO_PS4_TOOLCHAIN conforme a documentação: https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain

## Licenças e marcas

NEXUS STREMIO é um projeto independente e não afiliado à Smart Code OOD. Stremio é uma marca de seus respectivos titulares. O código do projeto não distribui filmes, séries, canais, add-ons de terceiros nem DRM. Os avisos das bibliotecas de terceiros estão em THIRD_PARTY_NOTICES.md.
