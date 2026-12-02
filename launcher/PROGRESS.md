# Launcher universal — trabalho em andamento

## Atualização — inicialização automática

- O build atual gera `Vlither-1.7.exe` na raiz e `dist/Vlither-1.7.exe`, idênticos; `dist/SHA256SUMS.txt` registra o hash. O executável anterior foi preservado em `build/launcher`.
- A inicialização automática seleciona, extrai/verifica e inicia o cliente, depois fecha a janela. Shift ao abrir ou `--advanced` impede a inicialização automática; o botão Avancado também cancela a contagem. As opções e modo portátil permanecem disponíveis.
- Clientes são extraídos por padrão para `%LOCALAPPDATA%/Vlither/Clientes`; configurações do jogo permanecem em `%LOCALAPPDATA%/Vlither`.
- O launcher x86 testa Vulkan/D3D no seu processo e incorpora um detector nativo x64 executado temporariamente para testar a arquitetura x64. A detecção cria dispositivos gráficos e verifica superfície, fila, extensões e formatos; ainda não cria uma swapchain e não garante equivalência completa com o cliente.
- Teste de arquivo único em pasta temporária vazia com acento e outro diretório de trabalho: abriu o launcher, selecionou Vulkan x64, abriu a janela do cliente e fechou o launcher. Seleção DirectX x64 exercitada no modo avançado por mensagens Win32 abriu o cliente. Testes não cobrem partida nem GPU antiga.
- Pendências: o fallback automático por falha gráfica comprovada não foi implementado; clientes Vulkan não oferecem sinal confiável para distingui-la de outras falhas. Opções incompatíveis são marcadas e impedidas ao executar, mas não desabilitadas visualmente. Falta validar extração sob ataques de alteração concorrente de diretórios, diagnóstico completo de Windows/RAM/disco, testes realmente offline e revisão de licenças. Não publicar enquanto essas pendências relevantes não forem resolvidas.
- SHA-256 do build atual: `38731cd5fe685708ac536bad3cb446f4e4a7a8d0029aa4a99b87d42d2a0d675b`; tamanho 7.495.754 bytes.

**Build para testes locais:** `dist/Vlither-1.7-Universal.exe` existe, mas não está validado para distribuição pública.

## Continuação — launcher integrado

- Interface Win32 x86 usa o detector gráfico, recomenda backend por arquitetura, oferece escolha manual, instalação no perfil ou portátil, reparo e lançamento do processo com diretório de trabalho correto. Opções indisponíveis são identificadas e bloqueadas ao tentar jogar, mas ainda não aparecem desabilitadas visualmente na lista.
- Quatro ZIPs são incorporados como recursos PE; dados deflate são extraídos com zlib ligada estaticamente, com hashes SHA-256 individuais, verificação dos arquivos existentes, reparo e barra de progresso por arquivo. Caminhos incorporados são validados; componentes reparse existentes são rejeitados. A segurança contra alterações concorrentes maliciosas de diretórios ainda requer auditoria.
- O build `scripts/build_launcher.ps1` gera o executável e `dist/SHA256SUMS.txt`. A construção requer GCC i686, zlib de desenvolvimento, windres e Python; o jogador não precisa dessas ferramentas.
- Em teste local por comando interno, os quatro pacotes extraíram fora do projeto em pasta com acento, e cada um dos quatro clientes extraídos abriu janela e fechou com código 0. A substituição de `logo.png` corrompido foi reparada e um `settings.dat` de teste foi preservado. O teste não equivale a partida completa nem a testes em Windows x86 real.
- A interface inicial foi capturada; correção de formatação foi aplicada depois da captura e requer nova verificação visual.
- Não existe fallback automático de Vulkan: o cliente não fornece sinal confiável que distinga falha gráfica de outros encerramentos. Não inferir falha gráfica apenas por código de saída ou tempo de execução.
- A checagem Vulkan ocorre no processo x86 do launcher. Ela não comprova disponibilidade do loader/driver Vulkan x64 nem todos os requisitos de swapchain do cliente. A compatibilidade para cada arquitetura ainda requer verificação separada e deve ser tratada como preliminar.
- Permanecem pendentes diagnóstico completo de SO, RAM e espaço, testes por interface das seleções, bloqueio visual das opções inválidas, log mais detalhado, validação offline e recuperação de falhas, e revisão de licenças para distribuição.

## Implementado

- `scripts/package_clients.py`: gera quatro ZIPs reproduzíveis, hashes SHA-256 do arquivo e de cada membro, exclui `settings.dat`/logs e verifica os dados gerados. Cópias de avisos de terceiros são adicionadas aos pacotes.
- `scripts/test_packages.py`: verifica ZIP, hashes, nomes duplicados e caminhos relativos dos arquivos produzidos.
- `scripts/build_clients.ps1`: chama os scripts Release dos quatro clientes e valida os pacotes. Requer ambiente de desenvolvimento; não é necessário aos jogadores.
- `src/graphics_probe.cpp`: módulo Win32 x86 integrado, com carregamento dinâmico de Direct3D e Vulkan, criação de dispositivo D3D e de instância/dispositivo Vulkan, extensão de swapchain, superfície Win32, formatos e fila gráfica com apresentação. Compilado e testado em uma GPU RTX 5060 Ti: ambos detectados, D3D 11_1.

## A fazer antes de distribuir

- Implementar interface, escolha manual/automática, arquitetura e sistema, GPU, RAM, espaço e modo portátil.
- Incorporar os quatro ZIPs ao PE x86 e implementar extração com validação de hashes, caminhos e pontos de reanálise, evitando gravação fora da pasta escolhida; testar reparo e preservação de configurações.
- Completar a checagem Vulkan de requisitos do cliente (incluindo seleção do dispositivo, formatos/capacidades e criação de swapchain), bem como arquitetura do loader e drivers; uma verificação x86 não comprova por si só suporte do caminho x64.
- Implementar criação e monitoramento do processo e fallback apenas para falha gráfica detectada, com registro e mensagem clara; ainda não há protocolo confiável para distinguir toda falha gráfica de encerramento normal.
- Criar workflow, pacote final, hash e testes dos quatro caminhos, sem rede, de corrupção e de incompatibilidade simulada. Não publicar automaticamente.
- Revisar direitos dos recursos de Slither.io e licenças: o projeto declara GPLv3, enquanto o arquivo incluído de Mongoose descreve GPLv2 ou licença comercial; verificar os termos exatos e eventual autorização antes de disponibilizar publicamente. Os avisos são incluídos, mas isso não resolve a revisão de compatibilidade.
- Não declarar suporte a Windows 32 bits ou GPUs antigas sem testes nesses ambientes.

## Último build local

- `dist/Vlither-1.7-Universal.exe`: PE x86 GUI, 7.251.958 bytes; hash em `dist/SHA256SUMS.txt`. Inclui avisos de licença de zlib e demais componentes.
- Envio automatizado do comando Jogar na interface iniciou a versão Vulkan x64 recomendada e abriu a janela do jogo; os quatro clientes também foram abertos separadamente a partir dos pacotes extraídos.
- A seleção manual não foi exercitada pela interface. Os testes internos de extração selecionaram cada pacote; não comprovam a experiência de seleção manual. O último build foi retestado com extração DirectX x64 após incluir licença zlib.
- Um teste inicial de isolamento por `LOCALAPPDATA` não isolou o diretório porque `SHGetFolderPathW` usa a pasta de perfil do Windows. O teste foi corrigido com `VLITHER_LAUNCHER_TEST_ROOT` restrito ao modo `--test-extract`; arquivos de teste anteriores foram extraídos no perfil real, sem apagar configurações.
