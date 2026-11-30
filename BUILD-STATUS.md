# NEXUS STREMIO — build status

## Compilação e pacote

- [x] Interface nativa SDL2 com navegação pelo DualShock 4
- [x] Login de conta por código/QR Stremio
- [x] Sincronização da coleção de add-ons
- [x] Catálogos Cinemeta reais: Ação, Lançamentos 2026, Comédia, Melhores Séries e Melhores Filmes
- [x] Catálogos de TV/Channel dos add-ons instalados
- [x] Aba Futebol com filtro de itens esportivos oriundos dos add-ons
- [x] Capas JPEG/PNG carregadas por HTTPS e decodificadas no PS4
- [x] Painel de detalhes dos títulos
- [x] GitHub Actions #33 compilou o PKG e publicou o artefato
- [ ] Teste de login, rede e capas em hardware PS4 Fat / firmware 13.52
- [ ] Streams, seleção de fonte, player de vídeo e legendas

## Categorias

- **Ação:** Cinemeta movie/top e series/top, extra genre=Action.
- **Lançamentos:** Cinemeta movie/year e series/year, extra genre=2026 nesta versão.
- **Comédia:** Cinemeta movie/top e series/top, extra genre=Comedy.
- **TV:** catálogos tv e channel fornecidos pelos add-ons da conta.
- **Futebol:** catálogos TV/Channel com metadados esportivos ou identificados pelo nome do catálogo.
- **Melhores séries:** Cinemeta series/imdbRating.
- **Melhores filmes:** Cinemeta movie/imdbRating.

Quando não há add-on correspondente para TV/Futebol, a tela mostra um estado vazio e orienta instalar uma fonte compatível. Não há canais ou partidas de demonstração inventados.

## Segurança e limitações

O QR contém apenas a URL de vinculação e o código temporário, nunca a senha nem a chave de sessão. O token temporário é trocado pela chave de sessão depois da autorização no serviço oficial do Stremio.

A chave de sessão e a coleção de add-ons são salvas em /data com permissões restritas. O cliente HTTPS usa a pilha do PS4 sem desativar a validação normal de certificados.

O player de vídeo ainda não foi implementado. O build bem-sucedido não substitui o teste no console real.

## Build confirmado

- Workflow: https://github.com/caiooshorts-cell/NEXUS-ROBLOX/actions/runs/46352672676
- Run: #33
- Commit: 4d19a3a1b02a571c291d468fa33303ddec87748a
- Artifact: NEXUS-STREMIO-PKG
- Artifact ID: 15346728156
- Tamanho: 5.975.509 bytes
- Expiração do artefato: 14/12/2026
- SHA-256 do ZIP do artefato: 37f087ee99b9c92e704c65dfbe101fcade8a856da21679a518622183a5a6321d
