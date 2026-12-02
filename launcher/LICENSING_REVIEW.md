# Revisão inicial de licenças para distribuição

Esta revisão técnica não substitui confirmação dos titulares de direitos ou análise jurídica. **Não publicar o pacote enquanto os direitos e as condições de distribuição não forem esclarecidos.**

## Mongoose

Os arquivos `app/src/external/mg/mongoose.h` e `mongoose.c` identificam Mongoose **7.13** e `SPDX-License-Identifier: GPL-2.0-only or commercial`. O `LICENSE` do projeto contém GPL versão 3 e o README original identifica o projeto como GPLv3. Se o código do cliente estiver disponível somente sob GPLv3 e Mongoose somente sob GPLv2, há uma incompatibilidade para o programa combinado sob essas licenças. A [FSF explica a incompatibilidade de GPLv2-only com GPLv3](https://www.gnu.org/licenses/license-list.html#GPLv2); a [Cesanta descreve o licenciamento GPLv2/comercial](https://mongoose.ws/licensing/).

Não foi encontrada, nesta revisão, evidência de licença comercial específica deste projeto nem autorização alternativa dos titulares. Confirmar as permissões efetivas e os termos do restante do cliente. Alternativas possíveis incluem obter licença comercial apropriada, autorização de relicenciamento dos titulares pertinentes ou substituir Mongoose por uma biblioteca compatível. [libwebsockets](https://github.com/warmcat/libwebsockets) é uma alternativa C sob licença permissiva, com avisos adicionais conforme a configuração de build; essa opção exigiria adaptação e testes de protocolo e não é uma substituição automática. Não alterar a rede sem testes de regressão e partida.

## Outros componentes e recursos

Os pacotes incluem avisos de GLFW, cimgui/Dear ImGui, STB, VMA, zlib, GCC runtime, winpthreads e da fonte Poppins. A [licença OFL da Poppins](https://github.com/google/fonts/blob/main/ofl/poppins/OFL.txt) acompanha os pacotes; verificar a proveniência das cópias concretas. O [repositório do Vlither](https://github.com/for-loop9/vlither) afirma que conteúdo e marcas do jogo pertencem a Slither.io; sua descrição atual também menciona uma permissão para disponibilização do código, mas não estabelece automaticamente os direitos necessários para esta distribuição específica dos recursos. Verificar versão, escopo e titularidade antes de publicar.

GPL e demais licenças podem impor obrigações de fornecimento de código-fonte correspondente, instruções e avisos. O executável único de teste não substitui a preparação e a disponibilização do código-fonte correspondente quando exigidas. Nenhuma publicação automática foi configurada ou realizada.
