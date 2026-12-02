# Vlither 1.7 — progresso Direct3D 11

**Localização atual dos pacotes DirectX:** `Vlither DirectX 64 bits` e `Vlither DirectX 32 bits` na raiz do projeto. Referências anteriores a `builds/DirectX11` neste histórico descrevem a localização anterior. As pastas `build` e `builds` foram ocultadas no Windows e continuam preservadas para compilação e para os pacotes Vulkan.

Backup original: `C:\Users\Gusttavo\Downloads\vlither-1.7\vlither-1.7-original-backup`.
O executável Vulkan x64 compilado está em `builds/Vulkan/x64`. Não substituir o original.

## Estado anterior

- [x] Tradução inicial dos shaders de jogo para `app/res/shaders/d3d11/game.hlsl`.
- [x] Compilação isolada das 11 entradas HLSL com `fxc` para Shader Model 4.
- [x] Implementação inicial de dispositivo e swap chain em `backend/direct3d11/d3d11_device.cpp`; compilação isolada x64.
- [x] Teste isolado do módulo de dispositivo: criação, redimensionamento e `Present(0)` retornaram sucesso na máquina atual, feature level 11_1. Não é teste do cliente.
- [x] Teste isolado de contexto e textura: carregamento do logo 300×300, apresentação, redimensionamento e encerramento bem-sucedidos. Não é teste do cliente.
- [x] Backend oficial ImGui DX11 1.91.0 e configuração inicial de target independente adicionados; Vulkan x64 recompilado após isolamento.
- [ ] Validar equivalência visual dos shaders e integrar o módulo de dispositivo ao cliente.

## Etapa 1 — Integração do dispositivo

- [x] Integrar dispositivo ao cliente principal e adaptar janela.
- [x] Selecionar backend em build independente; executáveis DirectX não importam Vulkan.

## Etapa 2 — Recursos gráficos

- [x] Vertex buffers, constant buffers, texturas e samplers.
- [x] Estados de blending, rasterização e profundidade.
- [x] Atualização dinâmica e reutilização de buffers de instâncias.
- [ ] Index buffers: não usados no caminho atual de triângulos em strip; necessários para investigar 9_3.

## Etapa 3 — Renderização completa

- [x] Integrar HLSL e implementar chamadas para cenário, cobras, alimentos, partículas, skins, sprites, textos e minimapa.
- [ ] Validar renderização em partida e equivalência da apresentação direta com a passagem final Vulkan.

## Etapa 4 — Interface

- [x] Integrar backend oficial ImGui DX11 correspondente à versão incluída.
- [ ] Preservar menus, configurações, controles e zoom; verificar equivalência visual.

## Etapa 5 — Compilação x64

- [x] Target independente e dependências de compilação.
- [x] Compilar e linkar Release `builds/DirectX11/x64/Vlither-1.7-DirectX11-x64.exe`.
- [x] Inspecionar imports: não há importação de Vulkan. Teste em máquina sem Vulkan ainda pendente.

## Etapa 6 — Validação funcional

- [x] Iniciar cliente x64 e capturar o menu visualmente; logo, campos e botões aparecem.
- [ ] Comparar visualmente com Vulkan e validar operação dos menus.
- [ ] Conectar aos servidores oficiais e entrar em partida.
- [ ] Verificar cobras, alimentos, skins, minimapa, zoom, controles e movimentação.
- [ ] Corrigir problemas e verificar encerramento.

## Etapa 7 — x86

- [x] Preparar compilador e dependências x86.
- [x] Compilar `builds/DirectX11/x86/Vlither-1.7-DirectX11-x86.exe`; processo abriu janela e respondeu ao fechamento nesta máquina x64.
- [ ] Validar imagem, partida e execução em Windows x86 real.

## Etapa 8 — Compatibilidade e desempenho

- [ ] Verificar feature levels 11_1, 11_0, 10_1 e 10_0 em hardware apropriado.
- [ ] Investigar 9_3 e limitações reais.
- [ ] Avaliar FPS, frametime, memória e input lag sem alterar física ou rede.

Nenhuma caixa de integração ou teste funcional deve ser marcada somente por compilar um módulo isolado.

### Investigação inicial de 9_3

As 11 entradas HLSL também compilaram com `fxc` para `vs_4_0_level_9_3` e `ps_4_0_level_9_3`. Isso não comprova funcionamento no equipamento. O caminho de desenho precisa usar `DrawIndexedInstanced` em vez de `DrawInstanced`, que não é suportado em 9_3; verificar também limites de texturas, recursos e integração ImGui antes de habilitar o nível. Referência: https://learn.microsoft.com/en-us/windows/win32/direct3d11/d3d11-graphics-reference-10level9-context

### Continuação e riscos conhecidos

- Estado anterior, substituído: os executáveis carregavam HLSL e importavam `D3DCOMPILER_47.dll`; os builds atuais incorporam bytecode e não importam essa DLL.
- A captura nativa de menu x64 mostrou interface renderizada. Uma tentativa automatizada de clicar em Play não produziu evidência confiável de partida; conexão, jogo, controles e estabilidade continuam pendentes.
- A ferramenta Computer Use falhou ao conectar o pipe nativo. A captura com PrintWindow funcionou no menu, mas não comprovou navegação.
- O Vulkan x64 foi recompilado com reconstrução forçada após as alterações, com sucesso.
- O renderizador DirectX atual desenha diretamente na swap chain na resolução 1x; comparar visualmente e verificar redimensionamento e modos de resolução antes de afirmar equivalência.

### Continuação — portabilidade, shaders e níveis de recurso

- A falha dos ícones foi causada por caminhos relativos ao diretório de trabalho e imagens nulas enviadas ao GLFW. A inicialização ancora os recursos na pasta do executável via APIs Unicode do Windows; ícones ausentes são ignorados e registrados.
- Teste de Vulkan x86 em cópia independente com espaços, `á` e `漢` no caminho e outro diretório de trabalho: janela abriu e encerrou com código 0. Teste removendo `icon_s.png`: janela abriu sem assertion e o log registrou o arquivo ausente.
- Vulkan x86 compilado usando headers e import library i686; o ImGui Vulkan usa identificador de textura de 64 bits também em x86. Pacote inclui DLLs de execução i686 do compilador.
- Bytecode DirectX do jogo e ImGui foi pré-compilado para SM4 e 9_3; verificar imports dos pacotes reconstruídos para confirmar eliminação de D3DCOMPILER_47.
- Diagnóstico `--d3d-feature-level=11_1|11_0|10_1|10_0|9_3`: inicialização e fechamento testados nos cinco níveis forçados na GPU RTX 5060 Ti; não equivalem a testes em GPUs antigas. 9_3 permanece experimental e exige seleção explícita.
- Durante o teste inicial 9_3, o usuário viu erro de criação de recursos: `CreateRasterizerState` falhou com depth clipping desativado. O caminho 9_3 foi ajustado e o teste de inicialização repetido; validação visual e compatibilidade de texturas NPOT repetidas ainda pendentes.

### Testes após reconstrução

- Os quatro pacotes Release foram reconstruídos. DirectX x64/x86 e Vulkan x86 abriram e encerraram com código 0 a partir de cópias independentes em caminho com `á` e `漢`, com diretório de trabalho diferente. Vulkan x64 também foi testado com diretório diferente e um ícone ausente. Os dois `app.exe` internos Vulkan passaram no mesmo teste.
- Atalho Vulkan x64 com diretório de trabalho externo abriu; isso simula acionamento pelo shell, sem inspeção manual no Explorador. A ausência de um ícone em testes Vulkan x64/x86 não provocou assertion, e foi registrada no log.
- O menu inicial Vulkan x64 e o menu DirectX x64 foram capturados visualmente e apresentam os mesmos elementos; essa comparação não valida as demais telas nem uma partida.
- Os quatro EXEs são subsistema GUI. Imports DirectX não incluem Vulkan nem D3DCOMPILER_47. Vulkan x86 inclui DLLs de runtime MinGW de 32 bits no pacote e precisa do loader Vulkan correspondente ao sistema.
- Todos os níveis forçados foram novamente abertos e fechados no DirectX x64 na RTX 5060 Ti com registro correto, inclusive 9_3 experimental. Testes de hardware antigo e visual em 9_3 permanecem pendentes.
- A captura do menu inicial em 9_3 forçado também mostrou logo, campos e botões. Não cobre cena de jogo nem restrições NPOT de GPUs 9_3 reais.
- TCP ao endereço exibido no menu `15.204.212.200:444` conectou; isso não comprova protocolo, conexão do cliente ou entrada em partida.
- Ao remover textura essencial de uma cópia DirectX x64, o nome foi registrado e o programa seguiu o caminho de erro (modo de teste sem diálogo). `create_game` agora retorna erro e o teste repetido confirmou código de saída 1; a abertura normal continuou retornando 0.
- `settings.dat` novo fica em `%LOCALAPPDATA%\Vlither`, com leitura legada ao lado do executável se o novo arquivo não existir. Logs ficam em `%LOCALAPPDATA%\Vlither\vlither.log`.
- Comandos de compilação reproduzíveis: `scripts/build_directx11.ps1` e `scripts/build_vulkan.ps1`, cada um com `-Arch x64` ou `-Arch x86`; dependem de Premake e toolchain de desenvolvimento apenas para compilação.
