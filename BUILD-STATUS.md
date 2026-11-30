# NEXUS STREMIO — build status

## Compilação e pacote

- [x] Interface nativa SDL2 com navegação pelo DualShock 4
- [x] Login de conta por código/QR Stremio
- [x] Sincronização da coleção de add-ons
- [x] 29 abas de catálogo com carregamento sob demanda
- [x] 19 gêneros compatíveis com filmes e séries do Cinemeta
- [x] Reality-TV, Talk-Show e Game-Show em séries
- [x] Lançamentos calculados pelo ano do relógio do console
- [x] Em Alta para filmes e séries
- [x] Melhores Séries e Melhores Filmes por ranking IMDb
- [x] Catálogos de TV/Channel dos add-ons instalados
- [x] Aba Futebol com filtro de itens esportivos oriundos dos add-ons
- [x] Capas JPEG/PNG carregadas por HTTPS e decodificadas no PS4
- [x] Painel de detalhes dos títulos
- [ ] Novo build PKG após ampliação dos catálogos
- [ ] Teste de login, rede e capas em hardware PS4 Fat / firmware 13.52
- [ ] Streams, seleção de fonte, player de vídeo e legendas

## Categorias

### Gêneros (filmes e séries)

Ação, Aventura, Animação, Biografia, Comédia, Crime, Documentários, Drama, Família, Fantasia, História, Terror, Mistério, Romance, Ficção Científica, Esportes, Suspense, Guerra e Faroeste.

### Gêneros de séries

Reality-TV, Talk-Show e Game-Show.

### Destaques

- **Lançamentos:** busca o ano atual do console, sem deixar 2026 fixo no código.
- **Em Alta Filmes / Em Alta Séries:** catálogos top do Cinemeta.
- **Melhores Séries / Melhores Filmes:** catálogos imdbRating do Cinemeta.
- **TV / Futebol:** itens dos catálogos dos add-ons da conta Stremio; não são canais ou partidas embutidos no PKG.

As abas são carregadas sob demanda ao serem abertas, para não atrasar toda a inicialização com dezenas de chamadas HTTPS. Cada catálogo armazena até 48 itens por carregamento.

## Segurança e limitações

O QR contém apenas a URL de vinculação e o código temporário, nunca a senha nem a chave de sessão. O token temporário é trocado pela chave de sessão depois da autorização no serviço oficial do Stremio.

A chave de sessão e a coleção de add-ons são salvas em /data com permissões restritas. O cliente HTTPS usa a pilha do PS4 sem desativar a validação normal de certificados.

O player de vídeo ainda não foi implementado. O build bem-sucedido não substitui o teste no console real.

## Base técnica dos catálogos

Os gêneros são lidos a partir dos valores publicados no manifesto oficial do Cinemeta. Os catálogos são obtidos por rotas movie/top, series/top, movie/year, series/year e imdbRating, de acordo com a categoria solicitada.

## Build anterior confirmado

- Workflow: https://github.com/caiooshorts-cell/NEXUS-ROBLOX/actions/runs/46352672676
- Run: #33
- Commit: 4d19a3a1b02a571c291d468fa33303ddec87748a
- Artifact: NEXUS-STREMIO-PKG
- Artifact ID: 15346728156
- Expiração do artefato: 14/12/2026

