# Stumix (antes "Estúdio")

App de gravação, edição e finalização de áudio. PWA em https://fbi0l.github.io/estudio/ (ramo `main`) e Stumix Desktop para Windows (JUCE, pasta `desktop/`, ramo `desktop`; versão em `desktop/CMakeLists.txt`; o workflow publica a versão nova em Releases sozinho).

## Combinados com o Fabio
- Pode publicar sempre que alterar algo, depois de testar (25/11/2026).
- Gravação sempre bruta, sem cortes; edição depois.
- Português do Brasil, explicações simples.

## Pendências
Ficam nas Issues do GitHub. Página de download pronta em baixar/ (issue #1 fechada). Multipista no celular pronta (1.14.0, motor `MPW` no index.html com as mesmas funções `mp*` do PC; `mpc()` escolhe o motor). Efeitos por faixa pela opção A ("Editar com efeitos" → Devolver à faixa; nativo: `mpFaixaWav`, `mpReceber` em pedaços base64, `mpSubstituir`). Opção B pronta (1.16.0): canal ao vivo por faixa (gate, EQ, compressor com ataque/retorno/mistura/filtro do detector), depois dos plugins, salvo na sessão (`canal` no sessao.json e na sessão do navegador) e na mixagem; medidor (LUFS M/S/I, pico, espectro 1/3 de oitava) na aba Faixas. Próximas: guia e "Sobre" com a aba Faixas.

## Microsoft Store
O Controle Inteligente de Aplicativos bloqueia cada .exe novo sem assinatura. Caminho escolhido (27/11/2026): Microsoft Store (MSIX, a Microsoft assina). Pacote em `desktop/msix/` (manifesto com `$NOME$`, `$PUBLISHER$`, `$PUBLISHER_NOME$`, `$VERSAO$`), montado no workflow com a identidade do Partner Center (conta pessoal do Fabio, fabioluan090@gmail.com, editor "Fbiol"; produto Stumix, ID da Store 9PJLLBLQ8NPM): `Fbiol.Stumix`, `CN=872D8B92-C539-4F8E-A65C-504859F62737`, PFN `Fbiol.Stumix_9xmr1tm6gntgr`. A sessão não consegue criar variáveis do repositório (403), por isso os valores estão no workflow. Artefato `Stumix-Loja-MSIX`; no ramo desktop o workflow também põe o `Stumix-Loja.msix` no Release da versão (baixa sem login). `empacotadoNaLoja()` desliga o atualizador próprio. Privacidade: `privacidade/`.
Envio 1 no Partner Center (09/12/2026): Preço, Propriedades, Pacotes (`Stumix-Loja.msix` 0.9.0.0, só Windows 10/11 Desktop), Listagem pt-BR (descrição, 9 recursos, 6 palavras-chave, 5 capturas de `/home/claude/t/loja_prints.py`, texto em `/home/claude/loja/listagem-pt-BR.md`) e Opções de envio (justificativa do `runFullTrust` em inglês) completos. Classificação etária salva (termos da IARC aceitos com autorização do Fabio). Enviado para certificação em 09/12/2026, publicação automática quando aprovar. Próximas versões: subir a versão no CMake, pegar o `Stumix-Loja.msix` no Release e fazer um novo envio no Partner Center.

## Visual
Tema "palco": fundo `#0E0F0C`, superfície `#16181A`, destaque verde-limão `#C8F169`, vermelho só na gravação, vidro nas barras (`--glass*` em `:root` do index.html). Fontes em `fonts/` (Manrope, JetBrains Mono, Unbounded só "stumix"). Logo: S de cabo de guitarra com plugue reto inclinado 15°.

## DSP compartilhado (não deixar divergir)
`desktop/Source/Canal.h` (C++) e as classes `Biquad`, `Canal`, `KMedidor` do index.html são a MESMA conta, linha por linha. Mudou um, muda o outro e roda `/home/claude/t/cruz.mjs` + `cruz.cpp` (diferença máxima tem que dar 0). As classes JS não podem ter acentos: o código delas vira o módulo do AudioWorklet (`DSP_SRC`). Medidor: os dois motores mandam blocos de 100 ms de energia K + bandas; as contas de LUFS ficam só em `MED` (index.html). Espectro em dBFS de seno, janela Blackman, nos dois lados.

## Testes
- Motor do PC: `EngineTest` (com o plugin VST3 de teste `StumixTesteGanho`); interface ponta a ponta: `desktop/autoteste.js`. Ambos rodam no Windows a cada envio.
- Faixas no navegador: `/home/claude/t/mpweb.py` (fluxo) e `mploop.py` (cabo de retorno falso de 80 ms: mede o atraso e confere que a faixa gravada cai em cima da base, 0 ms de diferença).
- Canal e medidor: `/home/claude/t/dsp_teste.mjs` (contas, em Node), `/home/claude/t/web_teste.py` (navegador, Playwright) e a seção "canal da faixa e medidor" do EngineTest. No Linux dá para compilar o EngineTest aqui (libasound2-dev; `cmake -S desktop -B /home/claude/build -G Ninja`).
- Placa que desconecta: teste "placa que desconecta" no EngineTest (placa falsa `TipoFalso`); `mp_mock.py` confere o aviso e a parada da gravação.
- Erro repetido (2x): nunca percorrer `x().getArray()` de um `var` temporário (o array morre no fim da linha; no Linux passa por sorte, no Windows dá zero). Guardar antes: `const var v = x();`.
- Erro conhecido: texto JS→nativo perde acento no Linux; nomes vão com `encodeURIComponent` e o C++ usa `URL::removeEscapeChars`; textos com acento no C++ sempre via `String::fromUTF8`.
