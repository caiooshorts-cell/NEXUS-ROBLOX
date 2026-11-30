# NEXUS STREMIO — build status

## Ferramenta de compilação

- [x] Repositório anterior reaproveitado
- [x] Pipeline GitHub Actions/OpenOrbis preservado
- [x] Metadados do PKG alterados para NEXUS STREMIO
- [x] Interface nativa inicial em SDL2
- [x] Cliente de rede HTTPS baseado nas APIs do OpenOrbis
- [x] Fluxo de vinculação de conta por código/QR
- [x] Troca de token por chave de sessão Stremio
- [x] Sincronização e persistência da coleção de add-ons
- [x] Build desta versão de autenticação confirmado (Actions #20)
- [ ] Teste de autenticação real no PS4 Fat / firmware 13.52

## Aplicativo

- [x] Menu lateral e cards de categorias
- [x] Eventos de joystick/DualShock 4
- [x] Solicitação do código de vinculação oficial
- [x] QR gerado localmente a partir da URL de vinculação
- [x] Polling de aprovação a cada 3 segundos, com limite de 5 minutos
- [x] Login por loginWithToken
- [x] addonCollectionGet e armazenamento da resposta
- [x] Armazenamento local da chave de sessão
- [ ] Exibição navegável dos catálogos e títulos dos add-ons
- [ ] Player de vídeo, áudio e legendas

## Segurança e limitações

O QR não contém a senha ou a chave de sessão. A autorização ocorre no site oficial de vinculação do Stremio. O token temporário só é trocado pela chave de sessão depois de a vinculação ser aprovada.

O código usa a pilha HTTPS do PS4 sem aceitar certificados inválidos por callback permissivo. Ainda é necessário validar a conectividade, certificados, endpoints e persistência em um PS4 real.

A implementação de login está no código; não declarar a sincronização funcional em hardware até o teste real. A geração de um PKG, sozinha, não prova a execução ou conectividade no console.


Build #20: https://github.com/caiooshorts-cell/NEXUS-ROBLOX/actions/runs/46351670774
Artifact: NEXUS-STREMIO-PKG (ID 15347005573; 5,975,506 bytes; expires 2026-12-14).
