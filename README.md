# NEXUS STREMIO — cliente nativo para PS4

Cliente homebrew independente para PlayStation 4, feito em C + SDL2 e compilado com OpenOrbis. O repositório foi reaproveitado do projeto NEXUS ROBLOX e agora é dedicado ao NEXUS STREMIO.

O projeto não é um aplicativo oficial da Stremio/Smart Code, não hospeda mídia e não distribui filmes, séries, canais ou add-ons de terceiros. Os catálogos são recebidos dos serviços de metadados e dos add-ons que o próprio usuário instalou na conta.

## Interface estilo streaming para TV

O aplicativo oferece 29 abas de catálogo, carregadas sob demanda quando você muda para cada uma:

- **Gêneros de filmes e séries:** Ação, Aventura, Animação, Biografia, Comédia, Crime, Documentários, Drama, Família, Fantasia, História, Terror, Mistério, Romance, Ficção Científica, Esportes, Suspense, Guerra e Faroeste.
- **Categorias de séries:** Reality Shows, Talk Shows e Game Shows.
- **Destaques:** Lançamentos do ano atual, Em Alta Filmes, Em Alta Séries, Melhores Séries e Melhores Filmes.
- **Catálogos da conta:** TV e Futebol, alimentados pelos add-ons instalados na conta Stremio.

Os gêneros são os valores declarados atualmente pelo manifesto oficial do Cinemeta; categorias específicas de séries são consultadas somente no catálogo de séries.

A tela usa abas superiores, cartões verticais com capas, seleção por controle e painel de detalhes. O aplicativo baixa capas JPEG/PNG a partir das URLs HTTPS retornadas pelo catálogo e decodifica localmente.

### Controles

- Setas para cima/baixo: trocar de aba.
- Setas esquerda/direita: navegar pelos títulos na aba.
- X: abrir detalhes do título selecionado.
- O / Círculo: voltar dos detalhes ou sair do login.
- OPTIONS: abrir login por QR.
- R: atualizar os catálogos quando estiver na tela principal.

### De onde vêm os catálogos

As categorias de gênero usam os valores publicados no manifesto oficial do Cinemeta. Os catálogos de gênero consultam filmes e séries quando o gênero existe nos dois tipos; Reality-TV, Talk-Show e Game-Show são exclusivos da lista de séries. Lançamentos usa o ano local do console. "Em Alta" usa os catálogos top, e os destaques usam imdbRating.

As abas TV e Futebol não possuem canais embutidos no PKG. O app lê os descritores de add-ons da coleção da conta e consulta catálogos declarados como tv ou channel. A aba Futebol aplica uma filtragem por nomes, gêneros e descrições esportivas. Caso a conta não tenha um add-on compatível, a tela informa que não há catálogo disponível; ela não inventa canais ou partidas.

## Login por QR

1. Selecione OPTIONS no controle ou a opção de login na interface.
2. O NEXUS solicita um código temporário ao serviço oficial de vinculação do Stremio e exibe o QR.
3. Escaneie o código com o celular e autorize a conta no site oficial.
4. O PS4 consulta a autorização, troca o token temporário por uma chave de sessão e sincroniza a coleção de add-ons.
5. Os catálogos são atualizados após a vinculação.

A senha nunca é colocada no QR. A chave de sessão é gravada em /data/nexus_stremio_auth.key; a coleção de add-ons é gravada em /data/nexus_stremio_addons.json. Os arquivos locais recebem permissões restritas.

Endpoints utilizados:
- GET https://link.stremio.com/api/v2/create?type=Create
- GET https://link.stremio.com/api/v2/read?type=Read&code=...
- POST https://api.strem.io/api/loginWithToken
- POST https://api.strem.io/api/addonCollectionGet
- Catálogos Cinemeta em https://v3-cinemeta.strem.io/catalog/...

A pilha HTTPS do OpenOrbis é usada sem callback permissivo para certificados inválidos.

## Limitações atuais

- Os 29 catálogos, títulos, capas e detalhes básicos estão implementados.
- TV/Futebol dependem de add-ons compatíveis instalados na conta Stremio.
- A tela de detalhes ainda não solicita streams nem reproduz vídeo. Player, legendas, seleção de fontes e controle de reprodução são etapas futuras.
- A compilação do PKG foi confirmada no GitHub Actions. O funcionamento da rede, login e decodificação de capas ainda precisa ser validado no PS4 Fat informado, firmware 13.52.

Uma compilação bem-sucedida prova que o aplicativo foi compilado e empacotado pelo SDK, não que a execução em hardware já foi testada.

## Compilação

1. Abra a aba Actions no GitHub.
2. Execute Build NEXUS STREMIO PKG ou envie um commit.
3. Baixe o artefato NEXUS-STREMIO-PKG quando o workflow terminar com sucesso.

Compilação local:

    git clone https://github.com/caiooshorts-cell/NEXUS-ROBLOX.git
    cd NEXUS-ROBLOX
    make

Requer Linux, Docker e OpenOrbis Toolchain. Consulte https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain.

## Licenças e marcas

NEXUS STREMIO é um projeto independente e não afiliado à Smart Code OOD. Stremio é uma marca de seus respectivos titulares. Nenhum filme, série, canal, conteúdo de add-on ou DRM é distribuído pelo projeto. Consulte THIRD_PARTY_NOTICES.md para os avisos de bibliotecas incorporadas.
