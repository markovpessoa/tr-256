# TR-256 — Gravador de fita multipista de 12 canais (2 bancos de 6)

Gravador multipista **C++17 + JUCE 9 + CMake** para Windows, baseado no
funcionamento do gravador de fita **Tape Recorder (TC-510-2)** (captura crua não
destrutiva, cadeia de processamento em tempo real, projeto `.rec` em JSON,
seleção de dispositivo com ASIO) e com a interface do painel
`gravador-6-pistas-v3.html` (arte de 6 faixas reaproveitada em dois bancos):
mesa de 12 canais em 2 bancos de 6 + master, deck com carretéis, VUs,
contador, waveform, transporte e retorno de reverb.

![Interface do TR-256](preview.png)

A interface usa o tema **Analog_01** (`assets/ui3d-Analog_01` como fallback embutido, pasta externa `skins/Analog_01`): console escuro em carvão com knobs 3D coloridos (pastas de cor x 100 quadros, 75x74 px, posicionados pelo `ui_layout.svg`), faders dos canais pelo `fader-path-ch1..6` do mesmo SVG, medidor **Bus Comp** estilo SSL com agulha no compressor do master, master com **GAIN OUT** (knob azul), medidores **OUT** (saída estéreo) e **GR** (limiter gain reduction) e **MONITOR OUT** (knob grande azul de 125x125 px, `Knob-azul-grande`), janelas e medidores em recessos escuros, displays de nome de pista em **verde de display antigo**, waveform em **marrom claro** (`#c4a484`), contador de tempo em **vermelho**, medidores de LED no esquema clássico **verde / amarelo / vermelho**, cap de fader próprio e botões de transporte/comp-meter próprios; a barra de título Windows fica **cinza escuro**.

O tema **Light** foi temporariamente retirado da aplicação para ser refeito depois: não existe mais a opção `LIGHT` no SETTINGS, o seletor de skin foi removido, `--skin` (inclusive `--skin light`) sempre abre no Analog_01 e `skin.txt` é ignorado. Os assets antigos (`assets/ui3d`, `export_ui-def`) e o código dormente continuam no repositório apenas como referência até o Light ser refeito. O painel **INFO** (botão na barra superior, traseira ilustrada/guia e atalho `Esc`) também foi removido, junto com os assets `backplate.png`.

![Interface do TR-256 - tema Analog_01](preview-Analog_01.png)

---

## O que já funciona

### Mesa de mixagem (12 canais em 2 bancos de 6 + master)

O console tem **12 canais** (`Ch 1`..`Ch 12`, arquivos `Pista 1.wav`..`Pista 12.wav`),
mas a arte física mostra **6 faixas por vez** sobre as mesmas seis colunas: o
**banco 1** exibe os canais **1-6** e o **banco 2** exibe os canais **7-12**.
Tudo (áudio, gravação, clipes Solo, medidores, mix e stems) vale para os 12
canais ao mesmo tempo; a troca de banco é apenas visual.

- **Setas de banco**: na parte inferior da primeira e da última coluna visível
  (dentro do painel do canal, logo acima da borda inferior e do waveform) ficam
  duas setas largas (46 x 16 px lógicos, maiores que as setas de posição sob o
  nome): a da esquerda mostra o banco anterior (`Channels 1-6`) e a da direita
  o próximo (`Channels 7-12`). A seta do lado sem banco fica apagada/
  desabilitada; clicar troca os seis canais visíveis na hora, atualiza o status
  (`Channels 1-6`/`Channels 7-12`) e o projeto sempre reabre no banco 1-6. As
  setas não entram no undo/redo.

Cada pista tem:

- **Nome editável** (duplo clique no nome, até 18 caracteres; aplicado em
  maiúsculas) e **número da pista dentro de um quadrado de cantos arredondados**
  (**badge de canal clicável**; texto claro sobre cores escuras e texto escuro
  sobre cores vivas conforme a luminância). Clicar no quadradinho abre um
  seletor em grade (callout escuro) com **12 cores predefinidas** — Green,
  Blue, Aqua, Coral, Mint, Sky, Orange, Yellow, Violet, Pink, Cyan e Cream — e
  marca com um visto a cor atual; a escolha vale para o quadradinho e para os
  clipes da pista no Solo, fica salva por canal no `.rec` (`channelColour`
  0..11) e entra no undo/redo. Projetos antigos sem o campo mantêm as cores
  padrão anteriores (pistas 1..6 = índices 0..5; canais novos 7..12 = 6..11).
  Logo abaixo do display de nome/entrada ficam duas **setinhas** (22 x 13 px
  lógicos, desenhadas em vetor): a da esquerda troca o canal de posição com o
  canal à esquerda e a da direita com o da direita; na primeira/última posição
  (1/12) a seta correspondente fica apagada/desabilitada. A troca move o canal
  inteiro: nome, cor, fonte/entrada, knobs/fader/pan/mute/solo/arm, amp/FX,
  clips, camadas e o áudio cru; o número do quadradinho passa a ser o da nova
  posição (1..12) e a cor acompanha o canal. Os arquivos `Pista N.wav`/`Pista N
  camada K.wav` não são renomeados: cada canal guarda a identidade do WAV base
  no campo `file` do `.rec` (e as camadas em `layers[].file`), então a ordem
  é restaurada ao reabrir o projeto. A troca entra no undo/redo (inclusive no
  histórico persistido entre sessões), é salva na hora e é ignorada durante
  gravação, exportação ou salvamento de pistas (mostra aviso no status).
  O seletor fecha ao escolher, clicar fora ou `Esc`, devolvendo o foco do
  teclado à janela principal; o nome continua em **laranja** e vem seguido do
  **badge de fonte de entrada** (`IN1`, `IN2`, `IN1+2`, `PIANO`, `S.PIANO`,
  `S.BASS`, `KICK`, `SNARE`, `HI-HAT`, `TOMS`, `CYMBAL`) com uma pequena seta
  (chevron): clique abre um **menu dropdown compacto** com os grupos **INPUTS**,
  **INSTRUMENTS** e **DRUMS** para escolher de qual entrada do dispositivo ou
  instrumento virtual (piano sintetizado, piano sampleado, baixo sampleado ou
  um dos cinco instrumentos de bateria GM) a pista grava/monitora. O **AMP**
  saiu do dropdown e virou um **insert por canal** ativado no painel lateral
  (botao **HACK ON/OFF** de largura total acima do seletor de tipo), valido para
  qualquer fonte inclusive os instrumentos sampleados. O item atual fica marcado com um ponto azul e
  `Esc`/clique fora cancela sem alterar a fonte.
- **ENTRADA**: trim de 0 a +24 dB (0,5 = 0 dB). Como no Tape Recorder, o ganho
  **não** é impresso no WAV cru; vale para monitoração e exportação.
- **HI-PASS** de 20 a 600 Hz (no mínimo = desligado).
- **EQ de 3 bandas**: Agudos (shelving 6 kHz), Médios (sino 1 kHz) e Graves
  (shelving 120 Hz), de -15 a +15 dB (0,5 = 0 dB).
- **EQ IN (Analog_01)**: botão por pista (`Eq-in-button/Eq-in-button_*.png`,
  32 × 45 px, Bounds `X=88, Y=324` repetido nas seis colunas visíveis) ao lado de
  HIGH/MID/LOW para **ativar/desativar o EQ de 3 bandas** da pista; o estado
  ativo é dourado (`active`), o desligado é cinza (`inactive`) e o clique
  pressionado usa `pressed`. Desligado faz bypass apenas de HIGH/MID/LOW (o
  **HI-PASS** com INPUT continua independente). O padrão é ligado
  (`eqEnabled = true`), o estado é gravado no campo `eqEnabled` do `.rec` e é
  restaurado ao abrir o projeto (a ativação do EQ IN não gera passo de
  undo/redo). Sem a imagem
  externa (Light/fallback embutido), o botão fica oculto e o EQ segue o
  padrão ligado (`eqEnabled = true`).
- **COMPRESSOR**: knob **QUANTIDADE** (0 = sem compressão, 1 = limiar −40 dB),
  ratio fixo 4:1, ataque de 5 ms, release de 250 ms e makeup automático; os
  quatro LEDs mostram a redução de ganho (0,5 / 1,5 / 3 / 6 dB). Quando o canal
  está em **MUTE** (ou silenciado por SOLO de outro canal), os LEDs de redução
  de ganho ficam apagados (`trackReductionDb = 0`) e voltam a acompanhar o
  compressor quando o canal fica audível.
- **ENVIOS**: **REVERB** (envio pós-fader para o barramento global) e **PAN**
  (equal-power em pista mono; balanço em pista estéreo).
- **GRAVAR**, **MUDO** e **SOLO** são botões quadrados pequenos (22 × 22 px)
  numa coluna à direita do fader no Light; no Analog_01 usam os novos sprites
  quadrados em relevo `ch-rec-button` (33×33), `ch-mute-button` e
  `ch-solo-button` (33×34) com estados `inactive`/`pressed`/`active`: tecla
  clara com bolinha coral para **GRAVAR** (arma a pista), **M** escuro para
  **MUDO** e **S** escuro para **SOLO**; o estado ativo fica iluminado
  (tecla mais clara). O fallback embutido usa os mesmos sprites.
- **Knobs 3D**: os oito knobs da pista são renderizados no painel Blender em
  metal claro escovado (anel e prato metálicos no fundo mais recente).
  No skin **Light** ficam em zigue-zague (INPUT, HPF, HIGH, MID, LOW, COMP,
  REVERB e PAN) e o JUCE desenha somente um **traço curto em grafite**
  (`#1e2023`, com leve sombra) na borda externa do knob que gira conforme o
  valor. No skin **Analog_01** o fundo tem a disposição pareada
  (INPUT+HPF, HIGH e MID, LOW e COMP, REVERB+PAN) e cada knob é um **quadro
  da sequência exportada de 100 imagens** conforme o valor (quadro 1 = 0,
  quadro 100 = 1). Em ambos, arrastar para cima/baixo (140 px = faixa
  completa), roda do mouse e duplo clique (reset) continuam funcionando.
- **LEDs de GR / medidor do compressor**: no **Light**, quatro pontos entre
  o knob PAN e o topo do fader (acesos com 0,5 / 1,5 / 3 / 6 dB de redução).
  No **Analog_01**, cada pista usa a sequência `comp-meter_0001..0030.png`
  (17 × 74 px, só a coluna de 5 LEDs) em `X = 76/227/379/531/682/834`,
  `Y = 485`, **calibrada para a escala impressa 3 / 6 / 10 / 14 / 20 dB**
  (de baixo para cima): os quadros-âncora `1, 7, 10, 14, 19, 30` mostram
  exatamente `0..5` LEDs acesos e o valor em dB é interpolado linearmente entre
  eles (ex.: 3 dB → quadro 7 com 1 LED; 6 dB → quadro 10 com 2 LEDs; 10 dB →
  quadro 14 com 3 LEDs; 14 dB → quadro 19 com 4 LEDs; 20 dB → quadro 30 com os
  5 LEDs; acima de 20 dB fica no quadro 30). Os sprites são recortados em
  transparência para não cobrir o fundo.
  O compressor do master no **Light** mantém os quatro pontos. No **Analog_01**
  ele usa o medidor **Bus Comp** estilo SSL assado no novo fundo (escala
  `0, 4, 8, 12, 16, 20 COMPRESSION`; 0 = sem redução à esquerda, 20 dB à
  direita): o JUCE desenha apenas a **agulha** vetorial (branca, sem
  contorno/sombra) a partir do pivô `bus-comp-center` do `ui_layout.svg`,
  recortada pela área `bus-comp-screen`, com comprimento proporcional à
  distância pivô–topo da tela e ângulo **calibrado por trechos nos seis ticks
  impressos**: 0 dB = `−46,5°`, 4 dB = `−28,9°`, 8 dB = `−10,95°`, 12 dB =
  `+7,0°`, 16 dB = `+25,45°` e 20 dB = `+45,0°` (medidos contra o pivô; a
  escala impressa é ligeiramente não linear) — redução maior que 20 dB fica no
  batente direito. A agulha segue `engine.getMasterReductionDb()` a 60 Hz. Os
  quatro pontos antigos do master são ocultados quando esse medidor existe no
  SVG (o fundo novo não tem mais os recessos de LED acima do fader antigo).
  O **limiter** fixo do master ganhou no **Analog_01** um display vertical de
  **gain reduction** na fenda `Limiter Gain reduction` (x≈1094,8..1112,6,
  y≈711,9..767,4; 12 LEDs vermelhos, escala 0..12 dB), logo à
  direita do knob **GAIN OUT**, sob o rótulo **GR**; os segmentos acendem
  **de cima para baixo** conforme a redução aumenta, atualizado por
  `engine.getLimiterReductionDb()` a 60 Hz e apagado sem redução. À esquerda
  do mesmo knob, na fenda `output meter` (x≈973,4..991,2, y≈711,9..767,4,
  sob o rótulo **OUT**), há um **medidor de saída estéreo** compacto (duas
  colunas L/R de 12 segmentos, verde/amarelo/vermelho) alimentado pelos picos
  do master (pós-limiter, antes do MONITOR OUT), com ataque imediato e release
  de 0,45 s.
- **Nome/entrada**: o nome editável (até 18 caracteres, maiúsculas) e o badge
  `IN1`/`IN2`/`IN1+2`/`PIANO`/`S.PIANO`/`S.BASS`/`KICK`/`SNARE`/`HI-HAT`/`TOMS`/`CYMBAL`
  (com seta de dropdown) aparecem dentro do recesso claro superior de cada canal
  (duplo clique renomeia; clique no badge abre o menu de fontes com
  **INPUTS**/**INSTRUMENTS**/**DRUMS**; botão direito abre o menu de contexto).
  A área dessa janela segue o mapeamento atualizado do SVG (`track-name-1..6`)
  e do fundo (`trackNameBounds`), com número, nome e badge centralizados
  verticalmente nela; sobre o metal claro o laranja e o azul usam tons
  escurecidos para contraste.
- **Fader**: cap 3D renderizado (`export_ui-def/Fader/Fader_0162.png`, 63 × 89 px,
  já exportado com transparência/alfa; no Analog_01, `Fader/Fader_0162.png`,
  56 × 80 px) deslizando sobre o trilho claro assado
  no painel, sem overlay por cima do cap; o corpo visível do cap é centralizado
  na coluna de pixels exata de cada trilho (mapeamento novo do SVG/render) e o
  curso vertical acompanha o trilho (canais e master 698..916 px lógicos no
  fallback; no Analog_01 com `fader-path-chN`/`fader-path-master` no
  `ui_layout.svg`, o **centro do cap** segue os limites Y mínimo/máximo e o
  centro X desse path — topo = valor 1, base = valor 0).
  0,707 ≈ unidade; canais vão até +6 dB (1,0) e o fader/GAIN OUT do master vai
  até +12 dB (1,0). No Analog_01 o cap de 56×80 tem o corpo centrado
  a 28,5 px da esquerda. Ao lado esquerdo do trilho fica o **medidor de
  LED** de 16 segmentos em **laranja** dentro do recesso claro de 18 px do
  render (segmentos apagados discretos em cinza e acesos em laranja
  escurecido, com os dois últimos em tom mais forte para contraste no metal
  claro), com pico pós-cadeia da pista. No Analog_01 os canais usam fendas de
  ~15,9 px (segmentos com ~12 px). No master atual do Analog_01 o medidor L/R
  antigo (fenda preta de **29,60 px**, x 984,20..1013,80, centro 999,00, com
  os dois bares de 12 px lado a lado) foi removido do fundo/mapeamento e fica
  oculto quando `Meter-Master` não existe no SVG; no seu lugar estão o knob
  **GAIN OUT** e o display **LIM**. O **Light** mantém os dois medidores L/R na
  fenda master de 23,95 px, e um mapeamento Analog_01 antigo com
  `Meter-Master` continua desenhando-os.

Master:

- A coluna central do painel 3D traz o **Reverb** no topo (LEVEL, TIME,
  PRE-DELAY, TONE — knobs assados com ponteiros) e abaixo o **Master**. No
  **Light** o master tem EQ de 3 bandas (HIGH, MID, LOW), compressor (COMP),
  saturação (SAT), quatro LEDs de GR entre SAT e o topo do fader, fader master
  (0,707 ≈ unidade, 1,0 = +12 dB) e dois medidores de LED L/R à esquerda do
  trilho. No **Analog_01** o fundo/mapeamento atuais trazem o medidor **Bus
  Comp** (`bus-comp-screen`/`bus-comp-center`), o knob **COMP** logo abaixo, os
  knobs **LOW** e **HIGH**, **SAT**, o knob **GAIN OUT** (`knob-gain-out`,
  `Knob-azul`), o medidor de saída **OUT** (`output meter`, estéreo L/R), o
  display de GR do limiter (`Limiter Gain reduction`, sob o rótulo **GR**) e o
  knob grande **MONITOR OUT** (`knob-monitor-out`, `Knob-azul-grande`,
  125×125 px). O
  antigo knob **MID** do master, o fader master e o medidor master L/R não
  existem mais nesse layout: são **ocultados** pelo mapeamento SVG (o
  parâmetro `eqMid` continua no DSP/`.rec` e editável no Light; o fader antigo
  foi substituído por GAIN OUT). O compressor do master continua tendo
  **Limiar** (0 a −40 dB) e o makeup salvo no projeto (0 a +12 dB) continua
  sendo aplicado, mas o antigo knob virtual **GAIN** foi **removido da
  interface**. O **limiter** é fixo em −0,1 dBFS (ataque instantâneo, release
  de 80 ms) e tem no Analog_01 o display vertical de gain reduction de 12 LEDs
  (0..12 dB).
- **GAIN OUT** controla o ganho de saída do master (mesmo parâmetro `fader` do
  `.rec`: abaixo da unidade mantém `2*v²` com 0,707 ≈ 0 dB; acima de 0,707 abre
  uma faixa extra até **+12 dB** em 1,0) antes do limiter; no Light o mesmo
  parâmetro continua no fader master com a mesma faixa. **MONITOR OUT** é um atenuador
  exclusivo da **saída ao vivo/monitoração**: aplicado depois do limiter,
  metrônomo e cliques, com rampa de 20 ms; o knob vai de mudo (0) até a unidade
  (0 dB) no máximo, com taper `v²` (o valor salvo em `monitorOut` usa
  0,70710678 = unidade) e **nunca passa de 0 dB**. O ganho e o teto final ficam
  no mesmo limite do limiter (−0,1 dBFS), então o MONITOR OUT não consegue
  clipar a saída da placa; ele **não** entra no WAV exportado nem nos WAVs crus
  e é persistido apenas como **preferência global do software** em
  `%APPDATA%\TR-256\monitor-out.txt` (não faz parte do `.rec` do projeto nem do
  undo/redo; campos `monitorOut` de projetos antigos são ignorados). As setas
  **↑/↓** da janela principal ajustam o mesmo **MONITOR OUT** em passos de
  **5%** do knob (0..100%; 100% = unidade 0 dB), atualizam o knob grande na
  hora, mostram `Monitor out: N%` no status e gravam a mesma preferência
  global. O display
  **LIM** lê `engine.getLimiterReductionDb()` a 60 Hz.

Retorno do reverb (global): **NÍVEL** (`LEVEL`), **TEMPO** (`TIME`, tamanho),
**PRÉ-DELAY** (`PRE-DELAY`, 0 a 80 ms no sinal wet) e **TOM** (`TONE`, 0 escuro
a 1 brilhante; damping do Freeverb), no painel **em cima do master**.

- **Mix A/B / Bypass global (barra superior)**: dois botões de texto
  compactos à esquerda do MONITOR. O primeiro mostra o mix ativo (**MIX A** ou
  **MIX B**) sempre em azul e, a cada clique, alterna para o outro snapshot e
  restaura o mix guardado nele; são dois snapshots completos de mixagem da
  sessão (todos os knobs/faders/EQ/comp/amp/FX/mute/solo das 12 pistas +
  master + reverb; não alteram fonte de entrada, armamento nem cor de canal e
  não incluem nomes/clipes/trim/BPM). Ao abrir um projeto os dois slots começam
  iguais ao mix carregado, com **MIX A** ativo; qualquer ajuste de mix
  atualiza automaticamente o slot ativo, e clicar alterna entre A e B
  (restaurando o snapshot guardado no slot de destino e passando a atualizá-lo);
  A/B são só da sessão (não vão para o `.rec`). O segundo botão é abreviado
  como **BYP** (tooltip `Bypass all mix processing...`) e liga/desliga o bypass
  global de processamento da mix:
  desliga HPF/EQ/compressor de canal, insert AMP + chorus/delay, reverb e
  EQ/compressor/saturação/limiter do master, mantendo ativos os faders, pans,
  MUTE/SOLO, input gain e clip gain (e o fader master/GAIN OUT) para comparar
  a mix processada com a mix crua no mesmo balanço; vale para playback,
  monitoração e `EXPORT MIX` (stems crus já não têm processamento). O estado do
  BYPASS também é só da sessão e é zerado ao abrir um projeto.

### Deck e transporte

- **Carretéis animados** no tape 3D: os 139 quadros exportados
  (`export_ui-def/Tape/Tape_0001.png`..`Tape_0139.png`, 628 × 391 px lógicos cada,
  embutidos como recursos RCDATA do executável) são desenhados na janela do
  tape em PLAY/REC (~200°/s, 1,8 s por volta) e acompanham REW/FFW com
  aceleração/desaceleração suaves: ao segurar REW/FFW os rolos vão para
  720°/s no sentido do scrub (inclusive durante o PLAY) e param quando o
  playhead chega ao início/fim do trecho. Como o carretel tem 3 janelas simétricas, o
  loop usa o conjunto completo ou o maior múltiplo de 46 quadros disponível
  (emenda visual contínua); se algum quadro faltar, o tape do fundo permanece
  como fallback. Os 139 quadros são decodificados **uma única vez** e mantidos
  no cache completo (~130 MB de RAM; `TapeFrameCache` em `Skin3D.cpp`),
  pré-carregados em segundo plano com prioridade baixa ao abrir o app ou
  recarregar os assets (F5), em vez de decodificar um PNG por quadro na thread
  de UI; o avanço e o repaint são sincronizados ao **vblank do monitor** via
  `juce::VBlankAttachment` (60 atualizações reais/s em monitor de 60 Hz), com
  o timer de 60 Hz mantido só como fallback quando não há vblank disponível
  (janela remota/sem display).
- **VUs L/R**: as escalas impressas e o texto “VU” vêm do render 3D; o JUCE
  desenha apenas as **agulhas brancas sem contorno/sombra** (140 px lógicos de
  comprimento) com ballistics (ataque rápido, retorno lento), pivotando nos
  pontos `VU-center-L`/`VU-center-R` do mapeamento. O
  retângulo de cada agulha é limitado pelas áreas de tela `UV-L`/`UV-R` do
  `ui_layout.svg` (no Analog_01 elas cobrem só o vidro/face visível, então
  a parte de baixo da agulha — o pivô fica abaixo da tela — é cortada como no
  medidor Bus Comp; no Light o SVG mantém a janela completa original de
  295 × 203 px lógicos). Os VUs leem o pico do master pós-limiter (antes do
  **MONITOR OUT**): o 0 do VU é um nível de referência e a zona vermelha depois
  do 0 é headroom, então a agulha passar do 0 é normal e não significa clipping
  digital — o limiter mantém o teto em −0,1 dBFS.
- **Contador** `MM:SS:CS`: dígitos em **laranja** usando a fonte digital
  embutida **`Digital Display`** (`digital_display/Digital Display.ttf`, copiada
  para `assets/fonts/DigitalDisplay.ttf`), dimensionados para caber e
  **centralizados de verdade na janela preta visível do deck** (a sobreposição
  de 612 × 147 px lógicos agora fica no centro da janela renderizada,
  canvas ≈ `(1452, 777.5)`, e o desenho desconta as folgas laterais e de
  ascent/descent da caixa de layout usando os contornos reais dos glifos, para
  dígitos e fantasma ficarem no centro óptico), com um leve brilho laranja ao
  redor dos segmentos; sem legenda. Atrás dos dígitos vivos há um `00:00:00`
  fantasma em laranja escurecido (segmentos apagados), desenhado sob o contador
  para dar profundidade de display de LED.
- **Waveform**: fica no **visor laranja de largura total** já embutido na base do
  painel 3D (1702 × 86 px lógicos, abaixo dos canais/master/deck), sem moldura
  própria, com a waveform **verticalmente centralizada no visor** ocupando
  quase toda a altura (64 px dos 86 px do visor) e apenas 4 px de margem
  lateral. Desenho tradicional: envelope simétrico preenchido em **tinta
  escura** (`#1b110c`), com contorno fino; sem áudio mostra uma linha central
  fina escura. Mostra
  **1024 bins** de visão geral (playhead em linha escura):
  - parado/tocando/pausado: visão geral do mix (soma das pistas audíveis com
    seus faders) e linha de playhead; **clique ou arraste na waveform posiciona
    o playhead** (durante o PLAY o arraste faz fade/silencia a reprodução e o
    metrônomo, como o REW/FFW, para não gerar cliques);
  - **Zoom e pan horizontais**: a **roda do mouse** sobre a waveform aproxima ou
    afasta a visão em torno do ponteiro (até ~0,25 s visíveis); **arrastar com o
    botão do meio** desloca a janela temporal como uma mão; **duplo clique**
    volta à linha do tempo inteira. O zoom acompanha waveform, grid, clipes,
    IN/OUT, punch e playhead (recortados ao visor) e **permanece ativo também
    durante a gravação** (REC/overdub/punch), sem trocar de modo;
  - **gravando (REC/overdub/punch)**: a visão/zoom/pan atuais permanecem na tela
    e a waveform **só é redesenhada no trecho que está sendo capturado**
    (`[início da captura, captura atual]`): sobre a visão geral é sobreposto um
    envelope ao vivo do sinal de saída, amostrado a cada **20 ms** (~50
    atualizações/s), que substitui o desenho apenas dentro desse intervalo.
    Fora dele a visão geral, o grid, os clipes (Solo), os marcadores IN/OUT e
    PUNCH, o playhead e o zoom continuam exatamente como estavam. Durante o
    pré-roll do punch-in nada é sobreposto (a waveform fica intacta) e numa
    linha do tempo vazia a visão cresce junto com a duração capturada. Ao parar
    (ou no punch-out) a visão geral é atualizada com a take final, mantendo o
    zoom/pan atuais.
  - **Grid de compassos**: o botão **GRID** no canto superior direito do visor
    ativa/desativa um grid minimalista (4/4 no BPM do metrônomo): em vez de
    linhas verticais completas, desenha **tracinhos curtos nas bordas superior
    e inferior** do display, sem rótulos, na posição temporal exata de cada
    compasso (ex.: 120 BPM = compasso a cada 2 s) e **subdivisões de tempo**
    (4 tempos por compasso) em tracinhos menores e mais suaves entre os
    compassos, escondidas automaticamente quando o zoom horizontal fica
    apertado demais. As subdivisões são só visuais; o snap continua por
    compasso. O estado do GRID é **persistido por projeto no `.rec`** (schema
    10, campo booleano `gridEnabled`, padrão `false` em projetos antigos;
    restaurado ao abrir o projeto e não incluído em templates nem no
    undo/redo). Desligado por padrão; acompanha mudanças de BPM e duração da
    linha do tempo e continua visível durante a gravação. O botão **GRID**
    também liga/desliga o **snap** ao grid (não há mais botão SNAP separado; com
    o GRID desligado a edição fica livre). Os botões
    **GRID/CENTER/IN/[--]/OUT/PUNCH IN/PUNCH OUT** ficam dentro de pílulas
    escuras com texto creme/realce para contraste sobre o laranja; os estados
    ativos de `GRID`, `CENTER`, `[--]`, `IN`, `OUT`, `PUNCH IN` e `PUNCH OUT`
    usam o **mesmo tom da waveform** (marrom no Analog_01, acompanhando
    `dark.waveformTrace` do `colors.json`), e os marcadores de punch no
    Analog_01 e as faixas de clipes da pista 1/5 usam tons de verde (sem
    laranja).
  - **Centralizar playhead (CENTER)**: o botão **CENTER** (entre GRID e IN)
    liga/desliga a rolagem centralizada. **Aceso** (mesmo tom da waveform): o
    playhead fica no centro horizontal do visor e a waveform, o grid, os
    clipes, os marcadores e o punch passam por ele conforme o transporte
    avança (PLAY, gravação e saltos/seek). Ao ligar, se a visão estava
    mostrando a linha do tempo inteira, o zoom vai para uma janela centrada de
    metade da linha do tempo (limitada a 1..8 s; em linha do tempo vazia usa
    4 s); se já havia zoom horizontal, o span atual é mantido. O playhead fica
    centralizado **desde o início do áudio (t = 0)** e também no fim da linha do
    tempo, mostrando uma margem vazia antes do áudio começar e depois de
    terminar. Com `[--]` aceso o playback continua limitado a IN..OUT, mas o
    playhead segue centralizado também no início/fim do trecho (o trecho fora
    de IN..OUT aparece escurecido em vez de escondido enquanto CENTER está
    aceso). A roda do mouse continua dando zoom mantendo o playhead centralizado; o
    arrasto com o botão do meio fica desativado nesse modo e o duplo clique
    restaura a janela centralizada padrão. **Desligado** (padrão): a visão
    permanece onde está e deixa de seguir o playhead. O estado não é
    persistido em `%APPDATA%` nem no `.rec`/undo/redo.
  - **Zoom vertical (somente em Solo)**: um knob compacto ao lado do botão
    **GRID** ajusta apenas visualmente a altura do envelope da waveform de
    **0,25× a 4×** (cerca de ±12 dB, padrão **1×** no centro; duplo clique
    volta a 1×). Arraste para cima/baixo ou use a roda do mouse sobre o knob.
    O knob só fica ativo quando há ao menos uma pista em **SOLO**; fora do modo
    Solo ele fica escurecido/desabilitado e a waveform volta a 1×, mas o valor
    do knob é mantido e reaplicado ao reentrar em Solo. O valor é **persistido
    globalmente** em `%APPDATA%\TR-256\waveform-zoom.txt` (0..1, `0.500000` = 1×)
    e restaurado ao abrir o software; duplo clique grava `0.500000`. É
    puramente visual: não altera áudio, playback, exportação, `.rec` nem
    undo/redo nem o zoom horizontal.
  - **IN/OUT ONLY ([--])**: o bot?o compacto que fica **entre IN e OUT** usa o
    s?mbolo **`[--]`** no lugar de texto e controla o trecho ativo IN..OUT.
    **Aceso**: ativa o enquadramento da waveform no intervalo marcado (a vis?o
    horizontal recebe zoom autom?tico para encaixar exatamente o trecho IN..OUT
    no display; waveform, grid, faixas de clipes, punch e playhead s?o
    desenhados nessa escala), omite os marcadores IN/OUT e **limita o
    playhead/reprodu??o** ao intervalo: durante o PLAY o playhead come?a no IN
    se estiver fora, para no OUT, clicar/arrastar na waveform e REW/FFW ficam
    restritos a IN..OUT. Com ele aceso, a roda do mouse continua dando zoom e o
    arrasto do bot?o do meio continua deslocando a vis?o, por?m ambos ficam
    limitados ? ?rea IN..OUT (duplo clique reencaixa no IN..OUT). **Desligado**:
    restaura a vis?o anterior com os marcadores de volta e **libera o
    playhead e a reprodu??o**: ? poss?vel posicionar o playhead antes do IN
    (ou depois do OUT) e tocar a m?sica desde antes do IN, atravessando IN e
    OUT at? o fim da linha do tempo, mesmo com o trim marcado (os marcadores
    continuam vis?veis e o **EXPORTAR** de mix continua respeitando IN..OUT).
    Fica desabilitado enquanto n?o h? IN e/ou OUT marcados; a escolha ?
    **persistida** em `%APPDATA%\TR-256\waveform-view.txt` (`on`/`off`) ao clicar
    no bot?o e restaurada ao reabrir o programa/projeto (se o projeto tiver
    IN/OUT marcados, o bot?o j? reabre aceso e com o zoom enquadrado; sem
    IN/OUT fica desabilitado at? marcar).
- **UNDO / REDO (barra superior)**: os dois botões-ícone de **setas curvas**
  (seta curva para a esquerda = desfazer; espelhada para a direita = refazer),
  no início do grupo direito da barra, desfazem e refazem até 50 passos de edição do
  projeto: takes de gravação/overdub (REC normal e punch em camadas), clipes
  (mover, aparar, fatiar, duplicar e deletar), knobs e faders das pistas,
  master e reverb, fonte de entrada, nomes de pista, BPM/volume do metrônomo e
  letras/anotações. Cada passo restaura o estado no motor e no `.rec`; nas
  takes gravadas também restaura o áudio da camada base e de todas as camadas
  de punch da pista (incluindo clipes, metadados `layers` e os WAVs em disco:
  um WAV substituído ou removido pelo undo/redo vai antes para `Backups/`, e
  um WAV base restaurado é regravado em segundo plano). Desfazer uma take que
  gravou numa pista vazia remove o `Pista N.wav` do projeto; refazer grava o
  áudio de volta. Edições contínuas do mesmo controle em menos de 0,5 s viram
  um único passo; o undo/redo aguarda o salvamento em andamento e fica
  bloqueado enquanto o transporte está gravando.
  **Ativações/estados de interface não entram no undo/redo**: SOLO/MUTE/GRAVAR
  (arm), EQ IN, metrônomo on/off, GRID, CENTER, `[--]` (fit da waveform),
  marcadores IN/OUT e PUNCH IN/PUNCH OUT, MONITOR e views da waveform ficam como estão no
  momento do desfazer/refazer (e continuam sendo salvos no projeto quando
  aplicável). Os botões só ficam ativos quando há o que desfazer/refazer;
  importar WAV ou **Limpar pista** recomeça o histórico (e apaga a pasta
  `History/` do projeto). Atalhos equivalentes: **Ctrl+Z** e
  **Ctrl+Shift+Z** / **Ctrl+Y** (desativados enquanto um editor de texto está
  em foco).
  **Histórico persistente por projeto**: pilhas `undo`/`redo`, estado atual e
  snapshots de áudio das takes são gravados em
  `<projeto>/History/undo-history.json` e
  `<projeto>/History/audio/<hash>.wav` (WAV 24 bits; snapshots de conteúdo
  idêntico compartilham o mesmo arquivo pelo hash) e recarregados ao reabrir o
  projeto/programa. Fechar e reabrir mantém os botões UNDO/REDO e seus passos,
  inclusive com a edição já desfeita (para refazer depois); o histórico é
  gravado no autosave, ao desfazer/refazer, ao finalizar uma take e no
  fechamento normal (mesmo antes do autosave), e ao trocar de projeto o
  histórico do projeto anterior é gravado antes de abrir o próximo. A pasta
  `History/` acompanha o projeto em renomear/mover/apagar; snapshots de áudio
  não mais referenciados são podados de `History/audio/` a cada gravação (o
  limite continua sendo 50 passos, também ao recarregar). Se o arquivo de
  histórico estiver ausente ou inválido, o projeto abre com o histórico vazio.
- **Transporte**: seis teclas na base do deck — REW, STOP (parar/rewind),
  PLAY (play/pause), **PAUSE** (pausa/retoma), FFW e REC. Cada estado
  (inactive/pressed/active) usa diretamente o bitmap correspondente exportado
  em `export_ui-def/<BOTÃO>/*.png` (102×76 px; STOP 103×76), colocado pixel a pixel
  sobre a tecla renderizada em `X=1137/1242/1348/1457/1564/1672`, `Y=861`
  (sem realces vetoriais por cima).
  - **REW/FFW** s?o cont?nuos enquanto segurados (mouse ou setas), a 10? a
    velocidade real, limitados ao trecho ativo: **0 e o fim da linha do tempo**
    ou, quando o bot?o `[--]` est? aceso e o trim est? marcado, **os limites
    IN/OUT** (o mesmo intervalo do enquadramento), tanto parado/pausado quanto
    durante o PLAY; com o `[--]` desligado, mesmo havendo IN/OUT marcados,
    REW/FFW percorrem a linha do tempo inteira (0..fim). Ignorados
    durante a gravação. Durante o PLAY, segurar REW/FFW **silencia suavemente**
    a reprodução e o metrônomo (fade de 6 ms; os saltos do playhead ficam
    inaudíveis) e, ao soltar, o áudio volta com fade-in na nova posição; o
    clique mecânico das teclas continua soando como retorno tátil. Enquanto
    REW/FFW estão segurados (mouse ou setas) e há movimento possível, o som de
    rolo `Som_Rolo.wav`/`roll.wav` toca em loop com fade de 20 ms; ele é
    misturado após o limiter/cliques (não é gravado, não entra nos medidores
    nem no export, e passa pelo MONITOR OUT). Ao chegar ao início ou ao fim do
    trecho ativo (início/fim da linha do tempo ou limites IN/OUT quando o trim
    está marcado), os rolos e o som de rolo
    param; se o playhead já estiver no limite, segurar o botão não inicia nem
    os rolos nem o som (o playback permanece silenciado até soltar). Se existir
    um `Som_Rolo.wav` na pasta de trabalho ou próxima ao executável (até 5
    níveis acima), ele substitui o `assets/transport-sounds/roll.wav` embutido.
  - **STOP** para o transporte (inclusive gravação), finaliza a take se houver e
    volta o contador para 0.
  - **PLAY** alterna play/pause; **PAUSE** pausa quando tocando e retoma quando
    pausado; durante a gravação, **PAUSE** (ou `Espaço`/PLAY) finaliza a take e
    **pausa o playback** no ponto atual (o som para e o contador fica parado);
    PLAY para automaticamente no fim da linha do tempo (ou no OUT quando há trim).
  - **REC** inicia/termina a gravação (precisa de ao menos uma pista armada) e
    finaliza e salva as pistas gravadas. Pressionar **REC** (ou `R`) durante uma
    gravação encerra **somente a captura**: a take é finalizada e salva e o
    transporte **continua em PLAY** do ponto atual, sem voltar o contador para 0;
    **PAUSE** para o playback (pausa) e **STOP**/**Esc** param e voltam a 0.
- **LETRAS E ANOTAÇÕES**: o botão **LYRICS** na barra superior abre um
  **painel lateral direito real** (441 × 1080 lógicos), encostado na borda
  direita do painel principal e usando exatamente a arte
  `Painel-lateral.png` do skin ativo (embutida em `assets/ui3d/lyrics_panel.png`
  e `assets/ui3d-Analog_01/lyrics_panel.png`). Com o painel aberto o canvas lógico
  cresce para **2261 × 1080** e a janela alarga para a direita mantendo a escala
  do console (sem cobrir nem cortar o painel principal); ao fechar, a janela
  volta à proporção 1820:1080. Há **um único espaço multilinha** para escrever
  letras e anotações juntas, com contagem de caracteres, fontes ampliadas para
  leitura à distância (texto 16 px, título 18 px e rodapé 10,5 px lógicos), X
  no topo para fechar
  e salvamento automático no campo `lyrics` do `.rec` (junto com o autosave
  normal, ~0,8 s após a última digitação). Projetos antigos que tenham `notes`
  separado mesclam esse conteúdo no espaço único ao abrir; o texto é recarregado
  ao trocar/abrir o projeto e não interfere nos atalhos de teclado enquanto o
  editor está em foco. O botão fica aceso quando o painel está aberto. O painel
  lateral usa paleta neutra em creme/cinza (sem azul): o `X` e a seleção de
  texto usam creme quente, enquanto o texto digitado permanece creme.
- **GRID / CENTER / IN / [--] / OUT / PUNCH IN / PUNCH OUT**: botões
  compactos (18 px de altura) no **canto superior direito da tela da waveform** —
  `GRID` ativa o grid minimalista de compassos em tracinhos nas bordas
  superior/inferior (com subdivisões de tempo menores entre os compassos) e,
  junto com ele, o **snap** ao compasso (segurar **Alt** durante o arraste
  desliga o snap temporariamente); `CENTER` liga/desliga a centralização do
  playhead com a waveform passando por ele durante a reprodução/gravação;
  `IN` e `OUT` marcam o trim, o botão `[--]` entre eles dá zoom para encaixar o
  trecho IN..OUT no display, e `PUNCH IN`/`PUNCH OUT` armam os pontos de punch;
  os marcadores são desenhados sobre a waveform. À esquerda do `GRID` fica o
  knob de **zoom vertical** da waveform, habilitado somente com alguma pista em
  Solo (ver seção Waveform).

### IN / OUT (trim) e Punch-in / Punch-out

- **IN / OUT**: botões no canto superior direito da waveform são **toggles**: o
  primeiro clique marca IN (ou OUT) no ponto atual do playhead e acende o botão
  com contorno no mesmo tom da waveform (marrom no Analog_01); um novo clique
  desativa/apaga aquele marcador (o outro
  permanece). Precisam de linha do tempo com áudio; não durante
  gravação/exportação; intervalo mínimo de 20 ms. Os marcadores
  aparecem na waveform como linhas em **vermelho muito escuro** (`#2b0b08`)
  com bandeirinhas e rótulos `IN`/`OUT`; as áreas fora do intervalo ficam
  escurecidas com tinta translúcida (ou o botão `[--]` entre IN/OUT dá zoom
  para encaixar só o trecho IN..OUT no display; a tecla `;` faz o mesmo toggle).
  Durante o PLAY com o botão
  `[--]` aceso, o playhead começa no **IN** (se estiver antes ou depois do OUT)
  e para no **OUT**; clicar/arrastar na waveform ou fazer scrub com o
  transporte rodando fica limitado ao intervalo. Com o `[--]` desligado, o
  playhead pode ser posicionado e tocado antes do **IN** (e depois do **OUT**)
  e a reprodução percorre a linha do tempo inteira, mesmo com os marcadores
  IN/OUT ativos (parado sempre foi possível posicionar livremente para marcar).
  O **EXPORTAR** renderiza somente o intervalo IN..OUT (com fades de 5 ms nas
  bordas) — os WAVs crus nunca são cortados. Os valores (`trimStart`/`trimEnd`,
  em segundos; `0` = início/fim da linha do tempo) ficam no `.rec` e são
  aplicados ao abrir o projeto; ao reabrir com IN/OUT salvos os botões já
  aparecem acesos. As teclas **[** e **]** fazem o mesmo toggle (marcam no
  playhead quando o marcador está inativo e limpam o marcador correspondente
  quando ativo, preservando o outro).
- **PUNCH-IN**: o botão **PUNCH IN** (canto superior direito da waveform)
  arma/desarma um marcador de punch-in no ponto atual do playhead (linha e
  bandeira em **azul-marinho escuro** `#0c1b2e` com rótulo `PUNCH IN` na
  waveform; só funciona com áudio na linha do tempo). Com o PUNCH IN armado e ao menos uma pista armada,
  pressionar **REC** (ou `R`) inicia a gravação em **pré-roll**: o transporte
  começa a tocar do playhead atual com as pistas existentes (inclusive as
  armadas, que tocam o áudio antigo) e a captura crua das pistas armadas só
  começa **exatamente no ponto de punch-in**, de forma precisa em amostras. Se
  o playhead já estiver no/depois do ponto, a captura começa na hora. O status
  mostra `Punch pre-roll...` (verde) durante o pré-roll e `Recording` (coral)
  quando a captura começa; a waveform permanece na visão geral (com o zoom/pan
  atuais) e passa a redesenhar ao vivo apenas o intervalo capturado a partir do
  punch-in. A captura é **não destrutiva em camadas**: cada pista
  armada grava em uma **nova camada superior** (buffer RAM próprio e arquivo
  `Pista N camada K.wav`, cujo sample 0 fica no ponto de captura); as camadas
  existentes (base e punches anteriores) não são alteradas nem somadas.
  Durante a captura ouve-se a entrada ao vivo (ou silêncio com MONITOR
  desligado); ao final, o novo clipe da camada nova cobre o intervalo
  capturado e passa a ser **o único som ouvido/exportado ali**, enquanto as
  camadas de baixo ficam guardadas e voltam a ser ouvidas onde a camada de
  cima for encolhida ou removida. Parar com REC/STOP antes de alcançar o punch
  não grava WAV nem deixa camada nova no projeto. Sem punch-out, depois do
  ponto de punch-in a captura em camadas continua até parar (o trecho anterior
  ao punch e o depois da parada continuam com as camadas existentes).
- **PUNCH-OUT**: o botão **PUNCH OUT** arma/desarma um marcador de punch-out no
  ponto atual do playhead (linha e bandeira em **azul-marinho escuro**
  `#0c1b2e` com rótulo `PUNCH OUT`,
  apontando para a esquerda; também exige áudio na linha do tempo). Pode ser
  usado junto com o PUNCH IN ou sozinho (nesse caso a captura começa na hora,
  no playhead atual). Com pelo menos uma pista armada, ao atingir o ponto de
  punch-out a captura é encerrada **exatamente na amostra do marcador**, a
  camada nova cobre o trecho capturado, as pistas armadas voltam a tocar a
  camada de cima existente depois do punch-out, a waveform atualiza a visão
  geral com a take final mantendo o zoom/pan e o transporte continua em
  **PLAY** (status `Punch-out - Playing` em laranja; depois `Track saved`). As
  pistas gravadas são salvas automaticamente: o arquivo `Pista N camada K.wav`
  da camada nova é escrito em segundo plano e o `Pista N.wav` base permanece
  intacto. O punch-out precisa ficar depois do punch-in/playhead; caso
  contrário o REC é recusado com aviso. Os marcadores PUNCH IN e PUNCH OUT
  continuam armados até serem desligados ou até trocar de projeto. As teclas
  **,** e **.** armam/desarmam PUNCH IN e PUNCH OUT no playhead,
  respectivamente (mesmo toggle dos botões).

### Clipes de overdub (Solo)

- Cada gravação/overdub concluído em uma pista armada gera um **clipe** próprio
  correspondente ao trecho efetivamente capturado (sem o pré-roll do punch-in e
  terminando exatamente no punch-out, quando houver). O take novo é gravado em
  uma **nova camada superior** (WAV próprio `Pista N camada K.wav`), mas os
  takes **não são empilhados visualmente**: ao finalizar, os clipes existentes
  de todas as camadas são divididos nos limites do trecho capturado
  (`splitClipsAtTime`, gerando peças esquerda/meio/direita) e o novo clipe cobre
  exatamente o trecho. Na prática a nova gravação **substitui o trecho gravado**
  na linha do tempo de forma **não destrutiva**: os WAVs antigos não são
  alterados, o áudio anterior continua guardado na camada de baixo (o pedaço do
  meio fica oculto sob a take; esquerda/direita continuam visíveis) e, se a take
  nova for aparada ou deletada, o áudio antigo é revelado. Em cada instante só a
  **camada mais alta** cujo clipe cobre aquele ponto é tocada/exportada — as
  camadas **não são somadas** — com **crossfade de 10 ms** (smoothstep) nas
  bordas do clipe novo sobre o áudio antigo do pedaço oculto. Só uma pista
  completamente vazia grava na camada base (0).
- Pressionar o botão **S** (**SOLO**) de uma pista ativa o **modo de clipes** no
  visor de waveform: os clipes da(s) pista(s) em solo aparecem como
  **retângulos de cantos arredondados** na posição temporal exata (preenchimento
  translúcido + contorno na cor da pista e nome da pista), em **uma única linha
  por pista** — sem linhas empilhadas por take/camada e sem rótulos `L1`/`L2`.
  A linha mostra apenas os trechos efetivamente ouvidos/exportados, resolvidos
  pela camada mais alta (`visibleClipSegments`): depois de um overdub aparecem
  lado a lado a peça antiga da esquerda, o clipe novo no lugar do trecho
  substituído e a peça antiga da direita. Se mais de uma pista estiver em solo,
  as pistas continuam em faixas empilhadas no visor (uma linha por pista).
  Desligar o solo remove a visualização de
  clipes e desabilita o knob de zoom vertical da waveform (ao lado do GRID),
  mantendo o valor salvo; com alguma pista em Solo o knob fica ativo e
  amplia/reduz apenas visualmente o envelope sem alterar os clipes editáveis.
- **Arrastar as laterais** de um clipe (perto da borda esquerda/direita; o
  cursor vira ↔) aumenta ou diminui o clipe: arrastar para dentro retira
  partes indesejadas e arrastar de volta para fora **restaura o áudio** até o
  limite original do clipe (duração mínima de ~20 ms). A edição é **não
  destrutiva**: o áudio de cada camada permanece no seu buffer/arquivo e apenas
  os limites do clipe controlam onde aquela camada está ativa (o que toca,
  exporta e aparece nos picos); nenhum WAV é alterado ao editar clipes.
  **Encolher ou deletar o clipe novo descobre o áudio antigo** guardado na
  camada de baixo (inclusive o pedaço oculto sob a take) e arrastá-lo de volta
  cobre o de baixo outra vez; as peças esquerda/meio/direita da camada antiga
  continuam alinhadas para essa revelação. Os limites atuais, o intervalo original
  (`fullStart`/`fullEnd`), a origem do áudio (`sourceStart`), a camada
  (`layer`) e o ganho do clipe (`gainDb`) ficam no `.rec`
  (`"clips": [{"start":..., "end":..., "fullStart":..., "fullEnd":..., "sourceStart":..., "layer":..., "gainDb":...}]`,
  salvos imediatamente a cada ajuste). O `sourceStart` é a posição na camada
  que toca em `start` (igual a `start` nos clipes normais); mover/duplicar
  mudam só a posição na linha do tempo, mantendo `sourceStart`, então o mesmo
  áudio da camada é reproduzido no novo local sem alterar nenhum WAV. A linha
  do tempo global acompanha a maior duração de áudio ou o maior fim de clipe
  (duplicatas podem estendê-la); sem nenhum clipe cobrindo um trecho, ele fica
  em silêncio (um clipe não ultrapassa seu intervalo original; takes
  posteriores em pista com conteúdo viram novas camadas e substituem o trecho
  na linha do tempo, sem sobrescrever WAVs nem apagar o áudio anterior, que
  fica guardado oculto).
- **Clip gain (Ctrl + mouse sobre o clipe)**: no modo de clipes (Solo), mantenha
  **Ctrl** pressionado e passe o mouse sobre um clipe para aparecer a **linha
  horizontal de clip gain** (creme sobre a waveform escura, com alça central e
  etiqueta `0.0 dB`/`+X.X dB`/`-X.X dB`). A linha fica no centro em 0 dB e o
  ganho varia de **−24 dB a +24 dB**. Com Ctrl pressionado, arraste verticalmente
  sobre o clipe para ajustar: **0,5 dB por pixel** (com **Shift**, 0,1 dB/px),
  com o valor arredondado para 0,0 dB perto do centro; o áudio do clipe é
  atualizado ao vivo durante o arraste (status `Clip gain: +X.X dB`) e o ajuste
  é confirmado ao soltar (status `Clip gain: +X.X dB (Track N)`, um passo de
  undo/redo, `.rec` salvo na hora). O ganho é **não destrutivo** (nenhum WAV é
  alterado): multiplica a leitura daquele clipe no playback, monitoração,
  exportação de mix e stems e no desenho dos picos da waveform; vale só para o
  clipe (não para a pista inteira) e é preservado ao mover, aparar, fatiar ou
  duplicar o clipe. Fica em `clips[].gainDb` (opcional, padrão 0 dB em projetos
  antigos; schema 9).
- **Mover clipe**: arraste o **corpo** do clipe (fora das laterais; cursor de
  mão) para a esquerda/direita. O clipe mantém a duração e leva o mesmo áudio
  (`sourceStart` não muda; `start/end` e `fullStart/fullEnd` deslocam juntos),
  limitado a `>= 0` e ao espaço livre entre clipes vizinhos da mesma camada
  (não atravessa nem sobrepõe outro clipe na mesma camada; camadas diferentes
  continuam podendo se sobrepor). Um clique simples no corpo do clipe (sem
  arrastar) seleciona e posiciona o playhead no ponto clicado.
- **Fatiar (Slice)**: com um clipe selecionado e o playhead dentro dele,
  pressione **S** ou use **botão direito → Slice at playhead (S)**. O clipe é
  dividido em dois clipes adjacentes na mesma camada, `[start, cut]` e
  `[cut, end]`, ambos mantendo o intervalo original `fullStart/fullEnd` para
  poderem ser reexpandidos; o clipe da direita recebe
  `sourceStart += (cut - start)` para continuar tocando exatamente o mesmo
  áudio na mesma posição. Nenhum WAV é alterado e a edição é salva
  imediatamente no `.rec`.
- **Duplicar clipe**: selecione o clipe e pressione **Ctrl+D** (ou **botão
  direito → Duplicate clip (Ctrl+D)**). Uma cópia é criada na mesma camada no
  próximo espaço livre a partir do fim do clipe, com a mesma duração e o mesmo
  conteúdo de áudio (`sourceStart` do original) — inclusive se o clipe for uma
  duplicata já deslocada. Com o **GRID** ligado (grid + snap ativos), a cópia
  começa na próxima linha de compasso livre (pula compassos ocupados por outros
  clipes da mesma camada); com o grid/snap desligado, começa colada no fim do
  original. Se a cópia
  passar do fim atual da linha do tempo, a linha do tempo é estendida e o
  áudio duplicado toca/exporta normalmente (os WAVs das camadas continuam
  intactos). Vários Ctrl+D seguidos vão preenchendo os próximos espaços livres
  (o clipe original permanece selecionado).
- **Grid + snap (botão GRID)**: o botão **GRID** no canto superior direito do
  visor controla as duas coisas ao mesmo tempo: desligado (padrão), não mostra
  linhas de compasso e a edição fica livre; ligado, mostra o grid minimalista de
  compassos em tracinhos nas bordas superior/inferior (4/4 no BPM do metrônomo,
  `4 × 60 / BPM` s; 120 BPM = 2 s por compasso, com subdivisões de tempo menores
  entre os compassos) e ativa o **snap** — mover, aparar as laterais, fatiar e duplicar
  encaixam as bordas/posições nas linhas de compasso: mover mantém a duração e
  encaixa o novo início na linha mais próxima; aparar encaixa a borda arrastada;
  fatiar encaixa o corte na linha mais próxima quando ela deixa pelo menos
  ~20 ms de cada lado (senão usa o playhead exato); duplicar usa a próxima linha
  livre. Segure **Alt** durante o arraste (ou desligue o **GRID**) para edição
  livre; não há botão SNAP separado, e o estado do GRID/snap é salvo no `.rec`
  do projeto (schema 10, `gridEnabled`) e restaurado ao reabri-lo — sem entrar
  no undo/redo nem nos templates (a tecla `/` liga/desliga o GRID como o
  botão). Se um encaixe colidir com um vizinho da mesma camada, o resultado é
  limitado ao espaço livre entre os clipes.
- **Deletar clipe**: no modo de clipes (Solo), clique num clipe para selecioná-lo
  (contorno mais grosso) e pressione **Delete** ou **Backspace**, ou clique com
  o **botão direito** sobre o clipe e escolha **Delete clip** no menu de
  contexto. O clipe é removido daquela camada (o áudio bruto da camada continua
  guardado no buffer/WAV, mas ela deixa de cobrir o trecho). Se era o clipe da
  camada de cima, a **camada de baixo (base ou punch anterior) volta a ser
  ouvida** naquele trecho; apagar todos os clipes de todas as camadas deixa a
  pista em silêncio. O `.rec` é salvo imediatamente e nenhum WAV é alterado. A
  **monitoração ao vivo** das pistas armadas (MONITOR) não depende de clipes: o
  sinal de entrada continua passando mesmo em pistas vazias/nunca gravadas; os
  clipes controlam apenas o áudio já gravado.
- Os clipes são recriados ao abrir o projeto; projetos antigos (schema 1/2) sem
  `"clips"` ganham um clipe base `0..duração` automaticamente, clipes sem
  `"layer"` são tratados como camada 0 (base) e clipes sem `"sourceStart"`
  assumem `sourceStart = start`. A edição de clipes fica desabilitada durante
  REC/exportação/salvamento.
- **Sons de clique** dos botões (`click-press.wav` / `click-release.wav`
  embutidos) misturados após o limiter com **atenuação de 6 dB** (ganho 0,5×)
  em relação aos arquivos originais, para ficarem mais discretos; não entram na
  gravação nem no export. O som de rolo para REW/FFW segurado
  (`Som_Rolo.wav`, cópia embutida em `assets/transport-sounds/roll.wav`) é
  reproduzido em loop, em volume unitário, com fade-in/out de 20 ms e a mesma
  regra de não ser gravado/exportado nem entrar nos medidores.
- **Status** agora aparece na área de mensagens da barra superior (ao lado do
  nome do projeto), com a cor do estado: "Tocando" (verde), "Gravando" (coral),
  "Pausado"/"Parado" (cinza), além dos avisos (ex.: "Arme uma pista",
  "Pista N salva", erros e exportação).

### Metrônomo (barra superior)

- **METRÔNOMO** (ou tecla **C**) liga/desliga o metrônomo e **− 120 BPM +** ajusta o andamento
  (30 a 300 BPM, números inteiros): clique em **−/+** (1 BPM por clique),
  **arraste** o número para cima/baixo (2,4 px por BPM; Shift = ajuste fino de
  0,5 BPM), use a **roda do mouse** sobre o controle (±2 BPM; Shift ±1) ou
  **duplo clique** no número para voltar a 120 BPM. A pílula **− 120 BPM +** é
  compacta (128 px lógicos de largura, contra 156 anteriormente), mantendo as
  zonas de **−/+** de 26 px nas pontas e o número/BPM centralizados.
- **Knob de volume** (mini knob verde entre METRÔNOMO e os LEDs de tempo):
  controla o volume do clique de **0 a 100%** (padrão **80%**). Arraste para
  cima/baixo (140 px = 100%), use a roda do mouse (±4%) ou duplo clique para
  voltar a 80%; o percentual aparece na barra de status durante o ajuste.
  Em 0% o metrônomo fica mudo.
- **4 LEDs de tempo** (4/4) entre o botão e o BPM: o 1º tempo de cada compasso
  acende em **coral (acentuado)** e os demais em **verde**, com brilho decaindo
  ao longo do tempo.
- O clique é sintetizado por amostra no callback de áudio
  (`Source/Audio/Metronome.h/.cpp`) e **alinhado à linha do tempo**: o tempo
  *k* cai em `k × 60/BPM` segundos a partir da posição 0, então continua em
  sincronia após pausar, reposicionar o playhead ou fazer overdub.
- Toca somente com o transporte em **PLAY** ou **REC** (inclusive durante a
  gravação/overdub). Cada 4º tempo é acentuado (1568 Hz, pico 0,42 × volume);
  os demais usam 1046,5 Hz (pico 0,28 × volume), com ataque de 1,2 ms e
  decaimento de ~11 ms (sem estalos no início/fim).
- É misturado **depois do limiter**, junto com os cliques dos botões: **não é
  gravado** nos WAVs das pistas, **não entra nos medidores** e **não sai no mix
  exportado**; também não depende do botão MONITOR.
- O estado (ligado/desligado), o BPM e o volume ficam no `.rec` e são
  restaurados ao abrir o projeto.

### Gravação multipista e overdub (modelo de fita)

- Cada pista é uma faixa estéreo independente (`Pista 1.wav` … `Pista 12.wav`,
  **WAV 24-bit estéreo** na taxa do dispositivo). As camadas adicionais (punch
  ou overdub não destrutivo) ficam em arquivos próprios `Pista N camada K.wav`
  (também 24-bit estéreo).
- A gravação é **totalmente não destrutiva**: o WAV cru guarda a entrada
  selecionada da pista, antes de trim, hi-pass, EQ, compressor, pan, fader e
  reverb, e nenhuma take apaga ou reescreve áudio já gravado.
- **Overdub**: com o transporte rodando (ou parado em qualquer posição), as
  pistas **armadas** gravam ao vivo a partir do playhead e as **demais tocam**
  suas faixas já gravadas através de suas cadeias — dá para gravar uma pista
  ouvindo as outras. Se a pista armada já tiver conteúdo, a take vai para uma
  nova camada superior e **substitui o trecho gravado** na linha do tempo; só
  uma pista vazia grava na camada base.
- **REC normal (sem punch armado)** em pista com conteúdo é **não destrutivo e
  substitui o trecho**: a take vai para uma **nova camada superior**
  (`Pista N camada K.wav`, com offset no playhead) e os WAVs existentes (base e
  camadas anteriores) não são alterados nem sobrescritos; ao finalizar, os
  clipes existentes são divididos nos limites do trecho capturado
  (`splitClipsAtTime`: esquerda, meio e direita — o meio fica oculto sob a
  take) e o novo clipe cobre exatamente o trecho capturado. A camada mais alta
  passa a ser a ouvida/exportada ali, com **crossfade de 10 ms** nas bordas
  sobre o áudio antigo; aparar/deletar o clipe novo revela o áudio anterior
  guardado. A linha de clipes no Solo mostra o resultado em **uma única linha**
  (peça antiga | take nova | peça antiga), sem takes empilhados. Só uma pista
  **completamente vazia** grava na camada base `Pista N.wav` (camada 0). A take
  entra no undo/redo: desfazer restaura os clipes originais anteriores à
  divisão e remove a nova camada/clipe (ou a base numa pista vazia) e refazer
  reaplica; camadas inalteradas não são regravadas nem geram backup.
- **Parar a gravação: REC mantém o playback; PAUSE pausa; STOP para**: com o
  transporte em REC, pressionar **REC** (o botão de transporte ou a tecla `R`)
  finaliza a captura e a take (clipe/camada, histórico undo/redo e
  salvamento em segundo plano) e mantém o transporte em **PLAY** a partir da
  posição atual — o contador não volta para 0 e as demais pistas continuam
  tocando. Pressionar **PAUSE** (ou `Espaço`) durante a gravação também finaliza
  e salva a take, mas **pausa o playback** no ponto atual (som para e contador
  fica no ponto); **STOP** e **Esc** finalizam, param o transporte e voltam o
  contador a 0.
- **Punch-in/punch-out em camadas (não destrutivo)**: quando o REC é iniciado
  com **PUNCH IN** e/ou **PUNCH OUT** armados, cada pista armada grava em uma
  **nova camada superior** (arquivo próprio `Pista N camada K.wav`, com offset
  do início da captura), mesmo numa pista vazia. As camadas de baixo (base e
  punches/overdubs anteriores) não são modificadas nem somadas; os clipes
  existentes também são divididos nos limites do trecho para o take substituir
  o segmento na linha única (sem empilhar takes). O som que se
  ouve e exporta em cada instante é
  sempre o da **camada mais alta** cujo clipe cobre aquele ponto: no trecho
  capturado, o novo clipe da camada nova substitui a audição das camadas de
  baixo (mesmo que a entrada gravada seja silenciosa); fora dele, vale a camada
  de cima anterior. Encolher ou deletar o clipe da camada de cima **revela a
  camada de baixo** (base ou punch anterior), pois o áudio dela continua
  guardado no seu buffer/arquivo. Nas bordas de cada clipe de camada superior
  (punch-in e punch-out) o playback e a exportação fazem um **crossfade de
  10 ms** (ganho complementar em smoothstep): no início do clipe a camada nova
  entra em fade sobre o áudio resolvido das camadas de baixo; no fim ela sai em
  fade enquanto a de baixo volta; se não houver camada inferior o fade é
  para/do silêncio. O WAV cru da take continua sem fade (a captura grava a
  entrada direta); o crossfade é aplicado na resolução das camadas no playback
  e no export. Com **MONITOR** desligado, apenas a entrada ao
  vivo fica muda na monitoração durante a captura — a camada nova é gravada
  normalmente.
- Fontes por pista: `IN1` (mono, entrada 1), `IN2` (mono, entrada 2),
  `IN1+2` (estéreo), `PIANO` (piano virtual sintetizado — o piano original
  continua disponível), `S.PIANO` (piano sampleado), `S.BASS` (baixo
  sampleado) ou os cinco instrumentos de bateria GM `KICK`, `SNARE`, `HI-HAT`,
  `TOMS` e `CYMBAL`; os oito últimos são alimentados pelo controlador MIDI —
  veja abaixo. Por padrão as pistas alternam `IN1`/`IN2`, permitindo gravar
  duas fontes mono simultaneamente (ex.: pistas 1 e 2 armadas). No `.rec`,
  `inputSource` vale `0`=IN1, `1`=IN2, `2`=IN1+2, `3`=PIANO, `4`=S.PIANO,
  `5`=S.BASS, `6`=KICK, `7`=SNARE, `8`=HI-HAT, `9`=TOMS, `10`=CYMBAL, `11`=AMP (insert; tipo em `ampModel`); valores
  antigos 0–5 continuam compatíveis.
- Gravação em RAM em blocos de 16 384 amostras (o callback de áudio nunca
  aloca nem toca no disco); ao parar, um **thread de fundo** grava o WAV da
  camada alvo (`Pista N.wav` só quando a pista estava vazia; `Pista N camada
  K.wav` no punch ou no REC/overdub sobre pista com conteúdo,
  via `.tmp` → troca atômica) e o `.rec` é atualizado com durações, camadas e
  clipes.
- O contador/limite da linha do tempo é a maior duração entre as pistas (e a
  posição corrente enquanto grava).

### Instrumentos virtuais MIDI (controlador USB → áudio)

- O TR-256 traz **oito instrumentos embutidos** que recebem o mesmo fluxo MIDI USB
  e entram como **fontes de áudio internas** (sem VST3/AU/CLAP, sem plugins e sem
  protocolos complexos): três melódicos (`PIANO`, `S.PIANO`, `S.BASS`) e cinco
  de bateria no mapa de percussão **General MIDI** (`KICK`, `SNARE`, `HI-HAT`,
  `TOMS`, `CYMBAL`):
  - **`PIANO`** (`inputSource: 3`, `VirtualPiano.h/.cpp`): o **piano sintetizado
    original**, mantido sem alterações — `juce::Synthesiser` com 20 vozes e
    síntese aditiva própria (parciais harmônicos com decaimento natural por
    parcial, resposta à velocidade, ataque curto e release rápido).
  - **`S.PIANO`** (`inputSource: 4`, `SampledInstrument.h/.cpp`): **piano
    sampleado** a partir do **Salamander Grand Piano V3** (Yamaha C5,
    Alexander Holm; edição SFZ+FLAC do FreePats, **CC-BY 3.0** — crédito e
    alterações em `assets/samples/CREDITS.txt`). São 180 amostras/180 zonas:
    30 notas-base a cada terça menor (A0..C8, MIDI 21..108) × **6 camadas de
    velocidade** selecionadas das 16 originais (camadas originais 1, 4, 7, 10,
    13 e 16, remapeadas para cobrir velocity 1..127). As amostras são mono
    16-bit 48 kHz, com decaimento natural, caudas cortadas em ~−55 dB (limite
    6 s, fade de 0,20 s), ataque curto, release suave no Note Off e sustain
    CC64 via `juce::Synthesiser`; 24 vozes com voice stealing e interpolação
    cúbica de 4 pontos no pitch-shift.
  - **`S.BASS`** (`inputSource: 5`, `SampledInstrument.h/.cpp`): **baixo
    sampleado** a partir do banco **Finger Bass YR** (Yamaha RBX, FreePats,
    **CC0 1.0**). São 12 amostras/12 zonas (E1..D#2, MIDI 28..39, com as regiões
    do SFZ cobrindo MIDI 26..45); fora dessa faixa o instrumento usa a amostra
    mais próxima transposta, para que as teclas do controlador sempre soem; 12
    vozes, resposta à velocidade, sustain CC64 e release de ~0,25 s.
  - **`KICK`** (`inputSource: 6`, `SampledInstrument.h/.cpp`, modo `drums`):
    bumbo no mapa GM — **35** e **36** usando as 5 camadas de velocidade
    `Kick_v1..v5` (35 e 36 disparam as mesmas amostras, sem transposição):
    5 amostras/10 zonas.
  - **`SNARE`** (`inputSource: 7`, modo `drums`): caixa no mapa GM — **37**
    side stick (`CrossStick_v1..v2`), **38** caixa principal (`Snare_v1..v5`
    mais `SnareChost_v1..v2` como camadas de ghost notes em baixas velocidades)
    e **40** caixa alternativa (`SnareOpen_v1..v5`): 14 amostras/14 zonas.
  - **`HI-HAT`** (`inputSource: 8`, modo `hiHat`): **42** fechado
    (`HHC_v1..v3`), **44** chimbal de pé (`HHF_v1..v2`, amostras próprias) e
    **46** aberto (`HHO_v1..v3`): 8 amostras/8 zonas. Quando chega **42** ou
    **44**, as vozes abertas (46) ainda tocando sofrem **choke** (fade de
    ~25 ms); Note Off não corta os hits.
  - **`TOMS`** (`inputSource: 9`, modo `drums`): **41** e **43** tom de chão
    (`Tom3_v1..v3`), **45** e **47** tom médio (`Tom2_v1..v3`) e **48** / **50**
    tom agudo (`Tom1_v1..v3`): 9 amostras/18 zonas.
  - **`CYMBAL`** (`inputSource: 10`, modo `drums`): **49** crash 1
    (`Crash1_v1..v2`), **57** crash 2 (`Crash2_v1..v2`), **52** e **55**
    china/splash usando o crash 3 (`Crash3_v1..v2`), **51** e **59** ride
    (`RideEdge_v1..v2`) e **53** campana (`RideBell_v1..v2`): 10 amostras/14
    zonas. Sem choke de prato: a cauda natural termina sozinha.
- Os instrumentos sampleados foram convertidos dos FLAC 24-bit originais para
  **mono 16-bit FLAC** com a tabela de zonas/velocidades embutida em packs
  `TR256PK1` carregados via BinaryData: `assets/samples/piano.pack` (~14,4 MB,
  48 kHz, só notas principais), `assets/samples/bass.pack` (~0,8 MB, 32 kHz) e
  os cinco packs de bateria `kick.pack` (~0,31 MB), `snare.pack` (~0,75 MB),
  `hihat.pack` (~0,86 MB), `toms.pack` (~0,73 MB) e `cymbals.pack` (~1,87 MB),
  todos a 44,1 kHz, sem corte de cauda, com nível normalizado por peça da
  bateria. No total a bateria ocupa ~4,5 MB embutidos (46 amostras/64 zonas) e
  ~16,3 MB de RAM em `int16`. Os samples são decodificados uma única vez em
  `AudioEngine::open()`, **antes de o dispositivo de áudio iniciar**, e
  guardados como `int16` compacto (~97 MB para piano+baixo, ~120 MB no total),
  então o callback de áudio não decodifica, aloca nem toca no disco. Créditos e
  proveniência (**CC-BY 3.0** do Salamander, **CC0 1.0** do baixo e os WAVs
  originais da pasta `Drums` em `Arquivos Multitrack/Samples/Drums`) estão em
  `assets/samples/CREDITS.txt` (as pastas FLAC/SFZ originais de piano/baixo
  ficam em `Samples/` no workspace e não são necessárias em runtime).
- O piano sintetizado `PIANO` continua sendo uma fonte separada de
  `S.PIANO`/`S.BASS` e dos cinco instrumentos de bateria: no menu dropdown do
  badge, **INPUTS** traz `IN1`, `IN2`, `IN1+2`; **INSTRUMENTS** traz `PIANO`
  (dica `synth`), `S.PIANO` e `S.BASS` (dica `sampled`); e **DRUMS** traz
  `KICK`, `SNARE`, `HI-HAT`, `TOMS` e `CYMBAL` (dicas com as notas GM:
  `35/36`, `37/38/40`, `42/44/46`, `41-50`, `49-59`), com o item atual marcado
  por um ponto azul. A gravação, monitoração, punch em camadas, clipes, faders,
  reverb, exportação e backups funcionam igualmente para os oito.
- A entrada é um **controlador MIDI USB** aberto via `juce::MidiInput` (MIDI 1.0
  comum: Note On/Off com velocity, sustain pedal CC64, All Notes Off/All Sound
  Off; qualquer canal 1–16, inclusive o canal 10 usado como padrão por kits de
  bateria GM). As mensagens entram por `MidiMessageCollector` e são drenadas por
  bloco no callback de áudio, sem locks/alocações de disco ou rede no caminho de
  tempo real.
- **SETTINGS** (painel lateral) reúne o driver/dispositivo/sample rate/buffer e a seção
  **MIDI INPUT**: seletor `Off` + dispositivos de
  entrada MIDI disponíveis, botão **REFRESH** (re-escaneia portas e tenta
  reabrir a selecionada), linha de status (`MIDI: <nome>`, `MIDI: off`,
  `MIDI: no input device found`, `MIDI: not connected - <nome>` etc.) e um ponto
  que fica **verde** quando mensagens MIDI estão chegando. Ao iniciar sem
  escolha salva, o app abre automaticamente a primeira entrada MIDI disponível;
  a escolha (inclusive `Off`) fica salva em `%APPDATA%\TR-256\audio-device.xml`
  (`midiInputEnabled`, `midiInputIdentifier`, `midiInputName`). A lista também
  se atualiza enquanto a janela está aberta (conectar/desconectar controlador).
- Para usar os instrumentos melódicos: abra o dropdown do badge da pista (clique
  no badge) e escolha **`PIANO`** (synth), **`S.PIANO`** (piano sampleado) ou
  **`S.BASS`** (baixo sampleado) no grupo **INSTRUMENTS**; arme a pista
  (**GRAVAR**) e toque o controlador — o instrumento escolhido é monitorado ao
  vivo (com **MONITOR** ligado) e gravado como **áudio PCM cru** normalmente.
  Como cada instrumento é renderizado em um buffer estéreo antes do loop das
  pistas, monitoração, gravação, punch-in/out, overdub, clipes, knobs/faders,
  reverb, exportação e backups funcionam sem nenhum caminho especial; o fluxo
  também funciona quando o dispositivo de áudio não tem canais de entrada
  (`hasInput == false`).
- Para tocar uma **bateria completa**: abra o menu do badge, escolha `KICK`,
  `SNARE`, `HI-HAT`, `TOMS` ou `CYMBAL` no grupo **DRUMS** e distribua os cinco
  em cinco pistas (ex.: pistas 1–5; a sexta fica livre ou recebe outra fonte),
  arme todas e toque o controlador no mapa GM (canal 10 ou qualquer canal
  1–16). Cada instrumento só responde às suas notas do mapa (veja a lista
  acima) e cada pista monitora/grava o seu próprio instrumento, permitindo
  mixar/pannear processar cada peça separadamente. Os hits de bateria são
  **one-shot**: Note Off não corta a cauda e CC64 não os afeta; cada nota
  escolhe aleatoriamente entre as camadas de velocidade e rodadas do SFZ,
  variando entre hits repetidos. O hi-hat aberto (46) é cortado por 42/44;
  pratos e tons deixam a cauda natural terminar.
- Os instrumentos virtuais são **globais**: se mais de uma pista armada estiver
  com a mesma fonte (`PIANO`, `S.PIANO`, `S.BASS`, `KICK`, `SNARE`, `HI-HAT`,
  `TOMS` ou `CYMBAL`), todas recebem/gravam o mesmo sinal daquele instrumento
  (não há separação de vozes por pista); pistas armadas com fontes diferentes
  (ex.: uma em `KICK` e outra em `SNARE`, ou uma em `S.PIANO` e outra em
  `S.BASS`) recebem cada uma o seu instrumento. Com `MONITOR` desligado, os
  instrumentos continuam sendo gravados nas pistas armadas, mas não são
  monitorados ao vivo.

### Simuladores de amplificador (insert AMP)

- O **AMP** nao e mais uma opcao do menu dropdown de fonte do canal (o grupo
  **AMPS** e a fonte `inputSource=11` foram removidos do seletor). Ele agora e
  um **insert por canal independente da fonte**, ativado diretamente no painel
  lateral pelo botao **HACK OFF/HACK ON** (373x30, largura total, x=34..407,
  y=148): o antigo seletor de input **IN 1**/**IN 2** foi removido do painel
  (a fonte ja esta no dropdown do canal). Funciona para qualquer canal, inclusive
  `PIANO`, `S.PIANO`, `S.BASS` e kits de bateria sampleados. O tipo de
  amplificador e escolhido no mesmo painel (`ampModel`: `0`=CLEAN, `1`=CRUNCH,
  `2`=LEAD, `3`=BASS). O amp continua **nao destrutivo**: a fonte escolhida no
  dropdown grava o WAV/camada **cru** e o insert (amp + cabinet + racks
  pos-amp) e aplicado apenas na monitoracao ao vivo, no playback e na
  exportacao. Assim, mudar o modelo ou os knobs depois faz um **re-amp** do
  audio ja gravado sem alterar nenhum WAV; desligar **HACK OFF** tira o insert
  inteiro (sinal cru), enquanto **BYPASS** dentro do gabinete desliga somente
  o amp + cabinet mantendo os efeitos pos-amp (CHORUS/DELAY) processando o
  sinal cru. Projetos antigos com `inputSource` 11..14 (AMP/legado) sao
  migrados ao abrir para `ampInsert=true` e `inputSource=ampInput` (IN1/IN2).
- O DSP minimo por pista (`AmpSim.h/.cpp`, sem alocacao, locks ou chamadas
  virtuais no callback de audio) segue drive -> saturacao assimetrica
  (`tanh`) -> DC blocker -> tone stack de 4 bandas (graves, medios, agudos e
  presence) -> filtro de gabinete (HP de 2a ordem + LP de 4a ordem, sempre
  ativo junto com o amp; o bypass cobre amp + cabinet) -> master. CLEAN tem ganho baixo e quebra suave; CRUNCH e LEAD tem scoop
  de medios embutido (mais ganho no LEAD); BASS usa filtro de gabinete mais
  escuro (LP ~3 kHz, HP ~45 Hz). O mesmo processamento e usado no callback
  de audio (monitoracao/playback, depois da captura crua) e no exportador
  offline (`MixdownExporter`), com reset dos filtros em seeks. Em pistas
  estereo o insert soma L+R para mono antes do amp e devolve a saida
  dual-mono.
- O painel **HACK** (antigo AMP SIMULATOR) aparece no painel lateral direito (mesmo slot
  441 x 1080 e arte `Painel-lateral.png` de PROJECT/LYRICS; o canvas cresce
  para 2261 x 1080 e a janela alarga mantendo a escala). Ele abre pelo botao
  **HACK** da barra superior (que abre/fecha o painel para o canal atual) ou
  pelo menu de contexto do canal (**Hack panel**) e mostra, de cima
  para baixo: as abas **CH 1**..**CH 12** em **duas linhas de 6** (CH 1..6 na
  primeira linha e CH 7..12 na segunda, botoes de 60x24 px com 5 px entre eles;
  troca o canal editado), o botao **HACK OFF/HACK ON** de largura total (373x30, x=34..407,
  y=148) que liga/desliga o insert no canal selecionado para qualquer fonte
  (o seletor de input foi removido do painel; a fonte fica no dropdown do
  canal), acima do seletor de tipo
  (a antiga secao **CABINET / BYPASS** com os botoes **CAB** e **BYPASS** foi
  removida), a linha `CHANNEL n` / `HACK: modelo` (ou `HACK: BYPASS`/`HACK OFF`), a linha de
  tipo do amp com os botoes **CLEAN**, **CRUNCH**, **LEAD** e **BASS**, o
  cartao do afinador, o cabecote de amplificador (mais baixo, 204 px de altura,
  em y=390..594) desenhado em vetor com os seis
  knobs (**GAIN**, **BASS**, **MID**, **TREBLE**, **PRESENCE**, **MASTER**) e os
  dois racks minimalistas **POST-AMP FX** (**CHORUS** azul e **DELAY** lilás),
  logo abaixo do cabecote e sem espaco vazio entre o amp e os efeitos. O
  cabecote tem a **mesma largura dos racks** (373 px, x=34..407, com o grille em
  x=52..389 e a face dos knobs em x=46..395) e **nao tem sombra embaixo** (a
  silhueta escura deslocada 4 px para baixo foi removida). O cartao de
  descricao do modelo e as duas linhas de aviso que ficavam logo abaixo do
  cabecote foram removidos; o **nome do modelo tambem nao e mais desenhado
  dentro do grille** (fica apenas no seletor de tipo acima do tuner e na linha
  de status `HACK: modelo`).
  O seletor de input foi removido do painel **HACK** (a fonte gravada e a do
  dropdown do canal); o afinador continua monitorando a entrada fisica salva em
  `ampInput` (padrao IN1; projetos antigos com IN2 mostram `IN 2`). O filtro de gabinete
  agora e sempre parte do amp (o campo legado `ampCab` e forçado a `true` ao
  carregar/salvar e o `AudioEngine`/`MixdownExporter` sempre processam o
  cabinet quando o insert esta ligado). Com **HACK OFF** o insert nao roda
  (`AmpSim` e `AmpPostFx` ficam fora do sinal); com **HACK ON** o status mostra
  `HACK: modelo` (ou `HACK: BYPASS` com o bypass do amp/cabinet). O botao **BYPASS** fica **dentro do proprio
  gabinete** (canto inferior direito do grille, 76x22 em x=300..376,
  y=546..568), faz o bypass **somente do amp com o cabinet junto**: o sinal
  segue cru para os racks pos-amp, que continuam processando o CHORUS e o
  DELAY conforme seus botoes ON/mix, na monitoracao/playback/exportacao;
  quando aceso fica em coral e a linha de status mostra `HACK: BYPASS`.
  Fechar pelo **X**; reabrir pelo botao **HACK** da barra ou pelo menu de
  contexto do nome da pista > **Hack panel**. Trocar a fonte do canal
  nao fecha mais o painel (o insert e independente da fonte); as abas permitem
  abrir os ajustes de qualquer canal mesmo com o insert desligado. O modelo
  escolhido aparece na linha de status e no seletor de tipo (nao e mais
  desenhado dentro do grille). Os
  knobs do cabecalho ficam centralizados horizontalmente e usam ponteiros
  neutros em creme; os knobs dos racks pos-amp usam a cor do respectivo rack
  (CHORUS azul, DELAY lilás); o cabecote nao tem alca superior nem o ponto
  vermelho/LED no canto superior direito; a area de gabinete e mais baixa
  (92 px) e o cabecote tem 204 px de altura, deixando o conjunto mais compacto.
- O **afinador cromatico (TUNER)** fica em um cartao proprio (373 x 128 px
  logicos, x=34..407, y=258..386) entre o seletor de tipo do amp e o cabecote
  (y=390): ele analisa o sinal **cru** da
  entrada fisica salva em `ampInput` (padrao IN1; com
  uma unica entrada o IN2 usa o mesmo sinal) e mostra a nota cientifica
  (ex.: `E2`, `A4`), o desvio em cents (`+12 CENTS`, `IN TUNE` dentro de
  ±5 cents com a cor verde de display no tema escuro), uma agulha no medidor
  -50..+50 cents com faixa central e o rotulo `IN 1`/`IN 2`; o layout e
  **simetrico**: o titulo `TUNER` fica a esquerda e `IN 1`/`IN 2` a direita no
  topo, a **nota grande aparece centralizada no meio do cartao** com o status
  (`IN TUNE`/cents/`NO SIGNAL`/`LISTENING`) centralizado logo abaixo e o
  medidor horizontal ocupa margens iguais (24 px) com ticks `-50`..`+50`
  simetricos e a agulha no centro; sem sinal mostra `--` e `NO SIGNAL` (ou
  `LISTENING` quando ha sinal mas ainda sem pitch estavel), segurando a
  ultima nota por ~0,75 s depois de a corda parar. O
  detector (`Tuner.h/.cpp`) decima a entrada para ~12 kHz e aplica YIN
  (diferenca normalizada acumulada) sobre os ~170 ms mais recentes, cobrindo
  ~30..1500 Hz (fundamentais de guitarra e baixo); roda no thread de mensagem
  a 25 Hz sobre uma copia sem bloqueio do tap de entrada cru do `AudioEngine`
  (`copyLatestTunerInput`, anel de 65.536 amostras por canal preenchido no
  callback com try-lock, sem alocacao no audio). O afinador e so monitoracao
  visual: nao altera o audio, nao e salvo no `.rec` e nao entra no undo/redo.
- **Efeitos pos-amp (CHORUS / DELAY)**: depois do amp (e antes do channel
  strip) ha dois racks minimalistas separados (`AmpPostFx.h/.cpp`) logo abaixo
  do cabecote, sem o titulo `POST-AMP FX` e sem espaco vazio entre o amp e os
  efeitos: **CHORUS** (azul, `#5b8cff`, y=604..744, altura 140, 3 knobs: **RATE**,
  **DEPTH**, **MIX**) e **DELAY** (lilás, `#c39bff`, y=756..896, altura 140,
  4 knobs: **TIME**, **FDBK**, **TONE**, **MIX**, celulas de 68 px e knobs em
  y+50) sao cartoes minimalistas tingidos de leve com contorno fino na cor do
  efeito, um pequeno ponto colorido e titulo na mesma cor, sem textos de
  rodape; cada um tem seu botao **ON/OFF** no canto direito do cabecalho
  (quando desligado o titulo/ponto/contorno ficam apagados, o botao mostra
  `OFF` e os knobs continuam editaveis guardando o valor para quando religar).
  O rack **DELAY** ganhou tambem o botao **SYNC** (58x22, lilás quando aceso)
  a esquerda do ON/OFF. Todos os controles sao normalizados 0..1, persistidos
  por canal no `.rec` e entram no undo/redo:
  - Chorus: `ampChorusOn` (padrao true), `ampChorusRate` (0.0714 ~ 0,45 Hz;
    0.1..5 Hz), `ampChorusDepth` (0.75 = 4,5 ms; 0..6 ms) e `ampChorus`
    (mix, padrao 0.30; 0..1) com delay modulado de base 12 ms, LFO em duas
    fases (90° entre L/R) e mistura `dry*(1-0,35*mix) + wet*0,65*mix`.
  - Delay: `ampDelayOn` (padrao true), `ampDelayTime` (0.2381 ~ 260 ms;
    60..900 ms, canal direito +60 ms no modo livre), `ampDelayFeedback` (0.40 =
    0,36; 0..0,9), `ampDelayTone` (0.5441 ~ 2,8 kHz; 0,8..8 kHz de passa-baixa
    no caminho de realimentacao; 0 = escuro, 1 = brilhante), `ampDelay` (mix,
    padrao 0.20; 0..1) e o par de sincronizacao `ampDelaySync` (padrao false) +
    `ampDelayDivision` (indice 0..7, padrao 3 = 1/8). No modo livre os ecos usam
    `ampDelayTime` em L/R com +60 ms no direito (60/120 ms no minimo, 900/960
    ms no maximo). Com **SYNC** aceso o tempo ignora `ampDelayTime` (que fica
    guardado para quando desligar) e trava no BPM do metronomo global:
    `60000/BPM * beats`, com os 8 divisores `1/16`, `1/8T`, `1/16D`, `1/8`,
    `1/4T`, `1/8D`, `1/4` e `1/2`; o knob **TIME** vira seletor de divisao com
    snap (double-click volta para 1/8), o rack mostra no rodape
    `SYNC <divisao> - <ms> MS`, o tempo sincronizado usa o mesmo valor em L e R
    (sem o +60 ms) e mudar o BPM no metronomo atualiza o delay e o texto ao
    vivo. O `MixdownExporter` recebe o BPM atual para exportar com o mesmo
    tempo sincronizado; em BPMs extremos o tempo e limitado pelo anel de
    131.072 amostras.
  Todos os parametros e os enables sao suavizados por bloco para evitar
  cliques (o rack inativo zera sua historia); `reset()` e O(1) (escritas
  validas por contadores) e limpa as caudas em seek/bypass/parada. O
  processamento roda em serie com o `AmpSim` na monitoracao, no playback e no
  export (`AudioEngine` e `MixProcessor` passam L/R separados para canais com
  insert AMP ativo,
  preservando a largura estereo sem mudar a lei de pan mono quando o insert
  esta ativo e o amp nao esta bypassado; com insert off ou bypass o L/R
  natural da fonte e preservado), enquanto a captura crua continua seca. Com **BYPASS** ligado apenas o `AmpSim` (amp +
  cabinet) e resetado e ignorado; os dois racks pos-amp continuam
  processando o sinal cru normalmente (CHORUS/DELAY conforme ON e mix). Com o
  rack em **OFF** sua contribuicao wet e zero (restam apenas o amp/cabinet e
  o outro rack). O
  `AudioEngine` e o `MixdownExporter` preparam instancias proprias por pista
  (~1 MB de buffers fixos por pista, alocadas no mixer/exportador); nenhum
  buffer e alocado no callback. Os buffers de delay tiveram o anel ampliado
  para 131.072 amostras/canal para cobrir o tempo maximo de 900 ms mesmo em
  192 kHz (limitado pelo anel quando necessario).
- Os ajustes do amp sao **por canal** (nao por take) e ficam guardados no
  `.rec` mesmo quando o insert esta desligado ou outra fonte esta selecionada
  na pista: `ampInsert` (padrao false; liga/desliga o insert inteiro),
  `ampModel`
  (padrao 0), `ampGain` (padrao 0.45), `ampBass`/`ampMid`/`ampTreble`/
  `ampPresence` (0.5), `ampMaster` (0.6), `ampCab` (true), `ampBypass`
  (false), `ampInput` (0 = IN1, 1 = IN2), `ampChorusOn` (true), `ampChorus`
  (0.30), `ampChorusRate` (0.0714), `ampChorusDepth` (0.75), `ampDelayOn`
  (true), `ampDelay` (0.20), `ampDelayTime` (0.2381), `ampDelaySync`
  (false), `ampDelayDivision` (3 = 1/8), `ampDelayFeedback` (0.40) e
  `ampDelayTone` (0.5441); todos normalizados 0..1 exceto
  modelo/botoes/entrada/on-off e o indice de divisao 0..7. Alteracoes de modelo, knobs e botoes entram no
  undo/redo junto com os demais parametros da pista (e a troca de fonte
  tambem). As cores seguem o skin ativo e o `colors.json` (F5 recarrega). O
  painel e puramente visual (sem VST/AU/CLAP, IRs, oversampling ou MIDI).

### Projeto e arquivos

- Pasta de projeto (padrão `Documentos/TR-256/My Project`, lembrada em
  `%APPDATA%\TR-256\last-project.txt`; a pasta-base da biblioteca fica em
  `%APPDATA%\TR-256\projects-folder.txt`):
  - `Pista 1.wav` … `Pista 12.wav` — camada base (camada 0) em capturas cruas
    24-bit estéreo;
  - `Pista N camada K.wav` — camadas adicionais (punch ou overdub não
    destrutivo; K = 1, 2, ...; 24-bit estéreo), com sample 0 no offset de
    captura salvo no `.rec`;
  - `<nome da pasta>.rec` — projeto JSON (formato `TR256Project`, schema 10) com
    nome, taxa, parâmetros de todas as pistas (knobs/pan/fader/mute/solo/fonte),
    clipes (`clips`, com `layer`, `sourceStart` e `gainDb`), camadas adicionais (`layers`:
    índice, arquivo e `offsetSeconds`), master, reverb, metrônomo, `gridEnabled`
    (estado do botão GRID/snap) e durações.
    Campos opcionais por pista do amp insert: `ampInsert` (padrao false; liga o insert em qualquer fonte), `ampModel` (0=CLEAN, 1=CRUNCH, 2=LEAD, 3=BASS), `ampGain`, `ampBass`, `ampMid`, `ampTreble`, `ampPresence`, `ampMaster`, `ampCab`, `ampBypass`, `ampInput`, `ampChorusOn`, `ampChorus`, `ampChorusRate`, `ampChorusDepth`, `ampDelayOn`, `ampDelay`, `ampDelayTime`, `ampDelaySync`, `ampDelayDivision`, `ampDelayFeedback` e `ampDelayTone`; `inputSource` aceita 0..10 (o antigo `inputSource` 11..14 e migrado para `ampInsert=true` + `inputSource=ampInput`).
    O schema 6 expande a máquina para 12 canais (tracks 1..12), o schema 7
    adiciona o delay sincronizado ao metrônomo (`ampDelaySync`, padrão false, e
    `ampDelayDivision`, padrão 3 = 1/8) e o schema 8 transforma o AMP em insert
    independente da fonte (`ampInsert`, padrão false, e dropdown sem o grupo
    AMPS; fontes legadas 11..14 viram `ampInsert=true` + `inputSource=ampInput`);
    o schema 9 adiciona o ganho por clipe (`gainDb`, opcional, padrão 0 dB =
    unidade, faixa −24..+24 dB) e o schema 10 adiciona `gridEnabled` (opcional,
    padrão false = GRID desligado);
    projetos antigos com 6 pistas (schemas 1..5) continuam
    compatíveis e carregam com os canais 7..12 nos padrões (`Ch 7`..`Ch 12`,
    `Pista 7.wav`..`Pista 12.wav`, cores 6..11) — sem `layer` = camada 0; sem
    `sourceStart` = `sourceStart = start`; sem `gainDb` = 0 dB; sem
    `gridEnabled` = false;
  - `<pasta-base>/Templates/<nome>.rectpl` - template de projeto (JSON `TR256Project` schema 10 sem áudio: configuração dos 12 canais, master, reverb e metrônomo; `clips`/`layers` vazios, `file` = `Pista N.wav`, `gridEnabled=false`, duração 0, trim/letras vazios e `armed=false`). A pasta `Templates` fica fora das pastas de projeto e não entra na lista de projetos.
  - `History/` — persistência do undo/redo do projeto:
    `undo-history.json` (formato `TR256UndoHistory`, schema 1, com `current`,
    `undo` e `redo` — cada passo guarda o `ProjectState` e a lista de snapshots
    de áudio `track`/`layer`/`present`/`offsetSamples`/`fileName`/`audioFile`)
    e `audio/<hash>.wav` (PCM estéreo 24 bits dos áudios de takes referenciados
    pelo histórico); recriada/atualizada ao gravar o histórico e apagada por
    importar WAV ou **Limpar pista**;
  - `mix/<projeto> (mix).wav` (pasta `Mix/` em projetos antigos; mesmo nome no Windows) - exporta??es de mix;
  - `stem/Pista N - <pista>.wav` - exportações de stems crus (12 WAVs 24-bit estéreo, mesmo comprimento);
  - Ordem dos canais: mover um canal troca suas pistas no `.rec` mas **n?o renomeia os WAVs**; o campo `file` de cada pista guarda o nome do WAV base do canal (`Pista N.wav`) e `layers[].file` guarda as camadas, ent?o o projeto reabre com a mesma ordem e os mesmos ?udios.
  - `Backups/` — cópias de segurança automáticas:
    - `Pista N anterior <data-hora>.wav` — versão anterior da camada base,
      copiada antes de o undo/redo regravar a base ou remover uma base que
      voltou a ficar vazia. O REC/punch/overdub sobre pista com conteúdo grava
      em nova camada e não reescreve a base, então não gera backup dela;
    - `Pista N camada K anterior <data-hora>.wav` — camada adicional (punch ou
      overdub) copiada para cá quando o undo/redo regrava seu WAV ou o undo
      remove a camada do projeto (o arquivo do projeto é substituído/removido
      em seguida);
    - `Pista N limpa <data-hora>.wav` (e `Pista N camada K limpa ...`) — WAVs
      movidos para cá pelo **Limpar pista** (nada é apagado de fato);
    - `<projeto> (anterior).rec` — cópia rolante da versão anterior do `.rec`,
      atualizada a cada salvamento; se o `.rec` principal estiver corrompido ou
      ilegível, ele é restaurado automaticamente dessa cópia ao abrir o projeto.
- **Painel de projetos (botão PROJECT da barra superior)**: o botão
  **PROJECT** abre/fecha a **seção de projetos no mesmo painel lateral direito**
  do console (441 × 1080 px lógicos, encostado à direita do painel principal e
  usando a arte `Painel-lateral.png` do skin ativo, com a janela alargando para
  **2261 × 1080**; o botão fica aceso quando aberto e o `X` no topo também
  fecha). É mutuamente exclusivo com **LYRICS**: alternar entre os dois botões
  troca o conteúdo do mesmo painel lateral sem fechar/reabrir a janela nem
  mudar a largura. O painel funciona como uma biblioteca de projetos:
  - **CURRENT PROJECT** mostra o projeto aberto; **LIBRARY FOLDER** mostra a
    pasta-base escolhida (o caminho completo aparece abaixo, com a dica de que
    cada projeto é uma subpasta dessa pasta). **CHANGE FOLDER** abre o seletor
    de pastas do Windows para escolher outra pasta-base (a escolha é lembrada
    em `%APPDATA%\TR-256\projects-folder.txt`; ao abrir sem escolha salva, a
    pasta-base é a pasta-mãe do último projeto, normalmente `Documentos/TR-256`).
    **REFRESH** reescaneia a pasta-base (útil após criar/renomear pastas fora do
    app).
  - **PROJECTS** lista as subpastas da pasta-base que parecem projetos TR-256
    (contêm algum `.rec` ou `Pista *.wav`), em ordem alfabética. O projeto
    aberto aparece destacado em **verde** (barra lateral, ponto e nome verdes,
    sem etiqueta de texto); clicar em
    outro item troca de projeto na hora (carrega `.rec`, WAVs das pistas e
    camadas de punch e atualiza o painel). Se a pasta escolhida contiver um
    projeto solto na raiz, ele não é listado como subpasta — escolha a pasta
    que contém as pastas dos projetos.
  - **RENAME** (botão-ícone de **lápis** em creme, 30x24, à esquerda da lixeira
    em cada linha) abre um diálogo
    `Rename project` com o nome atual já selecionado; `Enter`/`Rename` confirma
    e `Esc`/`Cancel` fecha sem mudar nada. O nome é validado como no
    **NEW PROJECT** (60 caracteres, caracteres inválidos do Windows
    substituídos, vazio recusado); nomes iguais ou já existentes e o nome
    reservado `Backups` são recusados sem tocar em nada. A pasta do projeto e o
    `.rec` são renomeados juntos (`<nome>/<nome>.rec`), sem alterar os WAVs,
    camadas, `History/`, `Mix/` ou `Backups/` internos. Se o projeto renomeado for o
    **aberto**, o app atualiza na hora o `projectName`/barra superior, o
    `projectName` gravado no `.rec`, o caminho usado pelo motor de áudio e o
    `last-project.txt` (quando a sessão não é `--project-folder`), mantendo
    áudio carregado e histórico de undo; nos demais projetos, ao abrir depois o
    nome da pasta passa a ser o nome exibido. A ação é bloqueada com aviso
    durante gravação, exportação ou salvamento de pistas e mostra
    `Project renamed: <antigo> -> <novo>` no painel e na barra de status.
  - **DELETE** (botão-ícone de **lixeira** em coral, 30x24, à direita de cada
    projeto na lista) apaga o
    projeto com confirmação: a pasta inteira (`.rec`, WAVs das pistas, camadas
    de punch, `History/`, `Mix/` e `Backups/`) é movida para
    `<pasta-base>/Backups/<nome> apagado <AAAA-MM-DD HH-MM-SS>/`, podendo ser
    restaurada manualmente pelo Explorer; a pasta `Backups` não entra na lista.
    Se o projeto apagado for o **aberto**, o app abre automaticamente o próximo
    projeto da biblioteca; se for o único projeto restante, a exclusão é
    recusada com aviso para criar/abrir outro antes. A lista e o status são
    atualizados (`Project deleted: <nome> (moved to Backups)`), e a ação é
    bloqueada durante gravação, exportação ou salvamento de pistas.
  - **TEMPLATES** (seção acima de NEW PROJECT): o combo lista **Empty Project**
    (padrão dos 12 canais) e os arquivos `<pasta-base>/Templates/*.rectpl` em
    ordem alfabética. O campo de nome + **SAVE** grava a configuração atual do
    projeto como template (mesmo nome sobrescreve; nome vazio mostra
    `Type a template name first`; sem áudio): preserva os 12 canais (nomes,
    fontes, cor, EQ/HPF, compressor, fader, pan, mute/solo, `ampInsert`/HACK,
    modelo/knobs/cabinet/bypass, chorus/delay/sync), master, reverb, metrônomo
    e BPM; remove clipes, camadas, durações, zera o arquivo base para
    `Pista 1.wav`..`Pista 12.wav`, limpa trim e letras/notas e desarma as
    pistas. **DELETE** (habilitado só quando um template salvo está selecionado)
    abre confirmação e move o `.rectpl` para `<pasta-base>/Backups`. O `.rectpl`
    é um `TR256Project` schema 10 normal produzido por `ProjectState::asTemplate`,
    então acompanha os campos/migrações atuais (o estado do GRID é zerado no
    template). Salvar/apagar template é
    bloqueado durante gravação, exportação ou salvamento de pistas.
  - **NEW PROJECT** cria uma subpasta nova dentro da pasta-base e já a abre: o
    campo de texto aceita o nome (vazio ou só espaços usa `New Project`;
    caracteres inválidos do Windows são substituídos, o nome é limitado a 60
    caracteres e nomes repetidos ganham sufixo `2`, `3`, ... para nunca
    sobrescrever um projeto). Se houver um template selecionado no combo de
    **TEMPLATES**, o `.rec` do novo projeto nasce dessa configuração (sem
    áudio/clipes/camadas); com **Empty Project** usa o padrão de 12 canais. O
    `.rec` inicial é salvo imediatamente, o novo
    projeto entra na lista destacado em verde (aberto) e o campo é limpo; `Enter` no campo
    também cria. Se não houver `.rec` num projeto aberto/adotado (por exemplo
    `--project-folder`), um projeto novo é criado e eventuais `Pista N.wav`
    existentes são adotados. Projetos sem áudio/clipes (novos com **Empty
    Project** ou criados a partir de um template) têm uma linha do tempo padrão
    de **8 s** (`AudioEngine::emptyProjectTimelineSeconds`, só enquanto não há
    áudio/clipes), permitindo dar **PLAY** para testar o metrônomo e ativar o
    **GRID** desde o início; ao abrir um projeto, os clipes do projeto anterior
    são limpos antes de calcular as durações (sem clipes fantasmas herdados).
  - Trocar de projeto, escolher pasta, criar, renomear ou apagar projeto é bloqueado com
    aviso no painel/barra de status enquanto houver gravação, exportação ou
    salvamento em andamento. Sessões iniciadas com `--project-folder` não
    gravam `projects-folder.txt` nem `last-project.txt` (a pasta-base inicial é
    a pasta-mãe do projeto aberto).
  - O painel lateral do PROJETOS usa paleta neutra em creme/cinza (sem azul):
    `CHANGE FOLDER`/`X` e os pontos de projetos inativos usam creme, a linha
    selecionada usa cinza neutro translúcido, o projeto aberto (barra lateral,
    ponto, nome e `CURRENT PROJECT`) e os botões `NEW PROJECT`/`SAVE`
    usam **verde**, o **RENAME** é um ícone vetorial de lápis em creme e o
    **DELETE** por linha é um ícone vetorial de lixeira em coral (botões
    compactos de 30x24 px, sem texto visível), e o foco/seleção dos
    campos de nome usa creme quente. A lista de projetos termina em y=768 para
    abrir a seção TEMPLATES (divisor em y=780, contador `N TEMPLATES`, combo e
    DELETE em y=816..844, campo de nome e SAVE em y=852..880, dica em y=886);
    NEW PROJECT segue em y=926..1028.
- Menu de contexto no **nome da pista** (botão direito):
  - **Importar WAV para esta pista…** — carrega qualquer WAV, converte para
    estéreo e reamostra por interpolação linear para a taxa do dispositivo,
    substituindo a pista (a camada base nova vira o único clipe; camadas de
    punch antigas saem do projeto);
  - **Limpar pista** — com confirmação, move o `Pista N.wav` e os arquivos das
    camadas de punch da pista para `Backups/` (recuperáveis manualmente) e
    esvazia a pista no projeto.

### Exporta??o (mixdown e stems)

- **EXPORT** na barra superior agora **abre o painel lateral EXPORT** (441 x 1080,
  mesmo slot e arte `Painel-lateral.png` de PROJECT/LYRICS/AMP/SETTINGS; a janela
  alarga para 2261 x 1080 e volta ao fechar; exclusivo com os outros pain?is).
  O bot?o fica aceso enquanto o painel est? aberto e o `X` fecha. O painel tem
  duas op??es de formato, **MIX** e **STEMS**, um cart?o de descri??o do formato
  selecionado, a pasta de destino (pr?-configurada em `<projeto>/mix` para MIX e
  `<projeto>/stem` para STEMS), os bot?es **CHOOSE FOLDER** (seletor nativo de
  diret?rios) e **USE DEFAULT** (volta ? pasta padr?o do projeto) e o bot?o
  **EXPORT MIX** / **EXPORT STEMS**. A escolha de pasta personalizada ? lembrada
  por formato enquanto o projeto estiver aberto e ? resetada ao trocar de projeto
  (voltando aos padr?es `/mix` e `/stem`). Barra de progresso e status aparecem no
  painel e o bot?o da barra mostra `Exporting N%` durante o processamento.
- **MIX**: renderiza a linha do tempo (ou somente o intervalo **IN..OUT**, quando
  o trim est? marcado) com todas as pistas aud?veis, mute/solo, cadeias de pista,
  amp/FX p?s-amp, reverb, EQ/compressor/satura??o/fader/limiter do master em
  `<destino>/<projeto> (mix).wav`, **24-bit est?reo**, na taxa do dispositivo, em
  thread pr?pria, com progresso e fades de 5 ms nas pontas. Os WAVs crus nunca
  s?o alterados. Nomes existentes recebem sufixo num?rico (`(mix) 2.wav` etc.).
  O **MONITOR OUT** n?o ? aplicado ao mix exportado (ele atua somente na sa?da ao
  vivo).
- **STEMS**: `StemExporter` renderiza **12 WAVs crus** (um por pista, **24-bit**
  est?reo na taxa do dispositivo), **sem processamento**: sem EQ, compressor,
  amp/chorus/delay, fader, pan, reverb, mute/solo nem processamento do master
  (o ganho/trim da pista tamb?m n?o ? aplicado; os clipes/camadas do timeline,
  incluindo cortes, movimentos, punches e crossfades de 10 ms das bordas de
  camadas superiores, s?o resolvidos como no playback cru). Todos os stems t?m
  **exatamente o mesmo comprimento**: o tempo total da linha do tempo do projeto
  (do zero ao fim, sem respeitar IN/OUT), com sil?ncio preenchido nas pistas
  vazias ou mais curtas; sem fades nas pontas. Nomes: `Pista 1 - <pista>.wav` ..
  `Pista 12 - <pista>.wav` (nome da pista sanitizado; cai para `Pista N` se
  vazio). Os arquivos s?o gravados primeiro como `.part` na pasta de destino e
  s? s?o movidos para os nomes finais depois que os 12 terminam; em erro ou
  cancelamento os `.part` s?o apagados e os stems anteriores ficam intactos.
  Stems existentes com os mesmos nomes s?o substitu?dos ao concluir. O progresso
  ? compartilhado pelos 12 arquivos; `MONITOR OUT` e o estado do transporte n?o
  afetam o resultado.

### Áudio, dispositivo e monitoração

- **SETTINGS** abre o **painel lateral de configurações** (mesmo slot 441 x 1080
  e arte `Painel-lateral.png` de PROJECT/LYRICS/AMP; a janela alarga e volta à
  proporção 1820:1080 ao fechar, sem janela separada): driver, dispositivo,
  canais de entrada/saída, sample rate, buffer e, na seção **MIDI INPUT**, o
  seletor/status/REFRESH do controlador MIDI usado pelos instrumentos virtuais
  `PIANO`, `S.PIANO`, `S.BASS`, `KICK`, `SNARE`, `HI-HAT`, `TOMS` e `CYMBAL`.
  Drivers compilados: **ASIO** (`JUCE_ASIO=1`), WASAPI e DirectSound; **ASIO é
  o preferido** quando há driver instalado. Configuração (inclusive a escolha
  de MIDI) salva em `%APPDATA%\TR-256\audio-device.xml`. O botão de
  **engrenagem** (SETTINGS) na barra fica aceso enquanto o painel está aberto;
  o `X` fecha, e abrir
  PROJECT, LYRICS, EXPORT ou o painel do AMP fecha o SETTINGS (são mutuamente
  exclusivos no mesmo slot). O tema Light foi retirado temporariamente, então
  não há mais a seção INTERFACE SKIN e o skin ativo é sempre Analog_01.
- Até 2 entradas e 2 saídas; com apenas 1 entrada o sinal é duplicado. Ao mudar
  o sample rate do dispositivo, as pistas carregadas são reamostradas para a
  nova taxa.
- **MONITOR** (barra superior, ligado por padrão) liga/desliga a monitoração das
  entradas ao vivo; gravação crua, playback e export continuam normais. A tecla
  **M** faz o mesmo toggle (veja os atalhos).
- O playback ao vivo do mix passa pelo mesmo `MixProcessor` usado no export
  (cadeia idêntica), com fades de 5 ms ao iniciar.
- O knob **MONITOR OUT** (Analog_01) controla apenas o nível da saída ao vivo
  (rampa de 20 ms, aplicada depois do limiter/metrônomo/cliques). É só
  atenuação: máximo = unidade (0 dB), sem boost, e o teto final é o mesmo
  −0,1 dBFS do limiter, evitando clipping na placa; não afeta gravação, WAVs
  crus nem exportação. O valor não é salvo por projeto: fica na preferência
  global `%APPDATA%\TR-256\monitor-out.txt` (restaurada ao abrir o software; girar
  o knob não marca o projeto como alterado nem entra no undo/redo). As teclas
  **↑/↓** também ajustam o MONITOR OUT em passos de 5% (veja os atalhos).

### Atalhos de teclado (janela principal)

- **Esc** - STOP (para o transporte e volta o contador a 00:00:00; durante a
  gravação finaliza e salva a take, como o botão STOP).
- **Home / End** - levam o playhead ao **início** (0) e ao **fim da gravação**
  (fim da linha do tempo), respectivamente. Parado ou pausado usam a linha do
  tempo inteira; durante o PLAY ficam limitados ao trecho IN/OUT ativo somente quando o bot?o `[--]` est? aceso (mesma regra do REW/FFW, waveform e `seekToNormalised`); com o `[--]` desligado usam a linha do tempo inteira mesmo tocando. São saltos instantâneos
  (não contínuos) e são ignorados durante a gravação para não alterar a take;
  não entram no undo/redo.
- **1..6** - arma/desarma o canal correspondente **do banco visível** no
  momento (1 = primeiro canal da tela ... 6 = sexto: no banco 1-6 são os
  canais 1..6; no banco 7-12 são os canais 7..12), mesmo efeito do botão
  GRAVAR; pressionar de novo desarma, tecla segurada não alterna repetidamente
  e a ativação não entra no undo/redo (ignorada durante a gravação para não
  alterar a take em andamento).
- **Espaço** — play/pause; durante a gravação, finaliza a take e **pausa** o
  playback no ponto atual (mesmo comportamento de PAUSE; som para, contador
  fica parado).
- **R** — inicia/encerra a gravação (precisa de pista armada); encerrar durante a
  gravação finaliza a take e mantém o playback em PLAY até PAUSE ou STOP/Esc.
- **C** — liga/desliga o metrônomo (mesmo efeito do botão METRÔNOMO; não entra
  no undo/redo).
- **M** — liga/desliga a monitoração das entradas (mesmo efeito do botão
  MONITOR; tecla segurada não alterna repetidamente, ignorada durante edição de
  texto e não entra no undo/redo).
- **[ / ]** — marcam **IN** / **OUT** no playhead quando inativos e limpam o
  marcador correspondente quando ativos (o outro marcador é preservado); mesmo
  efeito dos botões IN/OUT, incluindo a validação de áudio/mínimo de 20 ms e o
  bloqueio durante gravação/exportação/salvamento. Tecla segurada não alterna
  repetidamente; os marcadores continuam fora do undo/redo.
- **, / .** — armam/desarmam **PUNCH IN** / **PUNCH OUT** no playhead, como os
  botões da waveform (primeiro toque marca, segundo desliga; validações de
  ordem punch-in/punch-out e áudio continuam). Tecla segurada não alterna
  repetidamente.
- **;** — liga/desliga o **`[--]`** (zoom/limitação ao trecho IN..OUT), mesmo
  efeito do botão `[--]`: só ativa com IN e/ou OUT marcados, salva a preferência
  global em `%APPDATA%\TR-256\waveform-view.txt` e não entra no undo/redo. Tecla
  segurada não alterna repetidamente.
- **/** — liga/desliga o **GRID** (grade minimalista de compassos + snap), mesmo
  efeito do botão GRID; o estado é salvo no `.rec` do projeto (schema 10,
  `gridEnabled`), restaurado ao abrir, mas não entra no undo/redo nem nos
  templates. Tecla segurada não alterna repetidamente.
- **← / →** — REW/FFW contínuos enquanto segurados (10×; silenciam a reprodução
  durante o PLAY com fade); ignorados durante a gravação.
- **↑ / ↓** — aumentam/diminuem o volume do **MONITOR OUT** em passos de **5%**
  do knob (20 passos de 0 a 100%; 100% = unidade 0 dB) a cada toque; tecla
  segurada não repete o passo (solte e pressione de novo). O knob grande do
  master atualiza na hora, o status mostra `Monitor out: N%` e o valor vai para
  a preferência global `%APPDATA%\TR-256\monitor-out.txt` (não mexe no `.rec`,
  não entra no undo/redo e não altera gravação/exportação); funciona parado,
  tocando ou gravando sem interferir nas setas ←/→ de REW/FFW.
- **S** — fatia (Slice) o clipe selecionado no playhead (modo de clipes/Solo).
- **Ctrl+D** — duplica o clipe selecionado no próximo espaço livre (no grid se
  o GRID estiver ligado).
- **Delete / Backspace** — deleta o clipe selecionado (modo de clipes/Solo).
- **Ctrl+Z** — desfaz a última edição do projeto (clipes, knobs/faders,
  nomes, BPM/volume, letras; não inclui SOLO/MUTE/GRAVAR, EQ IN, GRID,
  `[--]`, IN/OUT/PUNCH, metrônomo on/off nem views).
- **Ctrl+Shift+Z** / **Ctrl+Y** — refaz a edição desfeita.
- **F5** — recarrega os assets do skin ativo das pastas externas
  `skins/Analog_01` (Light desativado) sem reiniciar o app.
- **Alt** (durante o arraste de um clipe) — desliga temporariamente o snap do
  GRID para posicionar/aparar livremente.
- Atalhos são ignorados enquanto o nome de uma pista está sendo editado.

### Interface

- **Todos os textos visíveis da interface estão em inglês** (barra superior:
  rótulo `PROJECT` + nome do projeto, `BPM` e status `READY`, `PLAYING`,
  `RECORDING`, `PAUSED`, `STOPPED`; título da janela
  `TR-256 - 12-track tape recorder`; seção `REVERB RETURN`; tooltips; painéis e
  diálogos). Na barra superior, os botões de comando de transporte/painéis são
  **somente ícone** (32 px de largura, sem texto visível; os nomes ficam nos
  tooltips): metrônomo (metrônomo inclinado), `MONITOR` (fones de ouvido),
  `HACK` (raio), `LYRICS` (documento com linhas), `PROJECT` (pasta), `EXPORT`
  (caixa com seta para cima), `SETTINGS` (engrenagem) e `UNDO`/`REDO` (setas
  curvas). O grupo de mixagem usa dois botões de texto compactos — **MIX A/B**
  (o rótulo mostra o slot ativo, `MIX A` ou `MIX B`, e cada clique alterna
  entre eles) e **BYP** (abreviação de Bypass, com o nome completo no tooltip)
  — à esquerda de `MONITOR`. Todos os toggles — **MONITOR**, **METRÔNOMO**,
  **MIX A/B**, **BYP** e os que abrem os painéis laterais (**PROJECT**,
  **LYRICS**, **HACK**, **EXPORT**, **SETTINGS**) — recebem um preenchimento
  **azul pouco saturado** (`#4f789b`, hover `#5b84a6`, pressionado `#436987`)
  quando ativos, com ícone/texto claro (`#f1f5f8`) e contorno cinza escuro
  neutro (o azul fica só no preenchimento, não no contorno); desligados ficam
  em cinza claro com ícone/texto cinza escuro. O ícone de `MONITOR` fica ao
  lado do ícone do metrônomo, no início do bloco do metrônomo (antes do knob
  de volume, LEDs de tempo e BPM), o grupo MIX A/B + BYP fica imediatamente à
  esquerda de MONITOR, e um **separador vertical discreto** antecede os ícones
  dos painéis laterais (HACK, LYRICS, PROJECT, EXPORT, SETTINGS), logo à
  direita de UNDO/REDO. Durante a exportação o botão `EXPORT` mostra uma
  pequena barra de progresso sob o ícone. Os nomes padrão de projeto e pistas também são em inglês
  (`My Project`; `Ch 1`..`Ch 12`). Projetos já
  existentes mantêm os nomes de pista salvos no `.rec`; os nomes `Ch N` valem
  para projetos novos (e pistas sem nome em `.rec` legado). Nomes
  de arquivos/pastas do projeto continuam os mesmos para compatibilidade
  (`Pista N.wav`, `Backups/`, `History/`, `mix/`, `stem/`, `.rec`; `Mix/` antigo continua abrindo como `mix/` no Windows).
- **Foco do teclado ao clicar no painel principal**: com um painel lateral
  aberto (PROJECT, LYRICS, HACK, SETTINGS ou EXPORT), clicar em qualquer área do
  console (canais, master, deck, waveform, toolbar, fundo) devolve o foco do
  teclado ao painel principal sem fechar o painel lateral; os editores de texto
  do painel lateral (letras/notas, nome do novo projeto/template etc.) perdem o
  foco e os atalhos globais (`Espaço`, `R`, `/`, `C`, `M`, letras/números etc.)
  voltam a funcionar imediatamente. Cliques dentro do próprio painel lateral ou
  dentro de um editor de texto do painel principal (renomear pista) mantêm o
  foco normal do editor. Implementado com `MainAreaFocusMouseListener`
  registrado em `Stage` (`addMouseListener(..., true)`) e removido no destrutor.
  Ao **voltar para a janela** por Alt+Tab, barra de tarefas ou clique na barra
  de título nativa, o foco do teclado também é devolvido ao painel principal
  (`MainWindow::activeWindowStatusChanged` + verificação no timer de 60 Hz
  quando o HWND do TR-256 está em primeiro plano mas não há componente JUCE
  focado), sem precisar clicar dentro do cliente; os atalhos voltam a
  responder imediatamente e editores laterais perdem o foco nessa ativação.
- Canvas lógico de **1820 × 1080** para o console (mais os **441 × 1080** do
  painel lateral quando PROJECT ou LYRICS está aberto): a imagem de fundo 3D
  completa do Blender (`export_ui-def/background_completo.png`, embutida sem
  recorte em `assets/ui3d/faceplate.png`), sem faixa extra acima da imagem. O
  redesign
  claro usa painel em metal escovado cinza (`#c0bfbd`), recessos claros para
  nomes das pistas e medidores dos canais, contador e fenda do medidor master
  em preto, VUs escuros e visor da waveform laranja (`#bf6734`, 1702 × 86 px
  lógicos). A barra de comandos fica sobreposta à barra de título renderizada
  (`top-bar`, à direita de “Multitrack Tape Recorder”) com texto/controles em
  grafite e acentos escurecidos para contraste; o mesmo vale para botões
  REC/M/S, LEDs de GR, nomes/badges das pistas, medidores dos canais e pílulas
  de marcadores sobre o laranja, enquanto os knobs usam **traços curtos em
  grafite** como marcadores vivos. Com o painel lateral fechado a janela trava
  a proporção **1820:1080**; com PROJECT ou LYRICS aberto, a proporção passa a
  **2261:1080** (console 1820 + painel lateral 441). Ao abrir ou fechar um
  painel lateral a janela é redimensionada mantendo a escala e
  **recentralizada na área útil do monitor** (`MainWindow::
  updateWindowForContentAspect` posiciona o centro no centro do `userBounds` e
  limita às bordas), em vez de só crescer para a direita. O fundo é sempre
  escalado uniformemente, então a imagem preenche a janela inteira sem cortes
  nem distorção.
- **Skin ativo (Analog_01)**: o tema Light foi temporariamente retirado para
  ser refeito. O SETTINGS não tem mais a seção **INTERFACE SKIN**, `skin.txt`
  é ignorado (o app sempre inicia no Analog_01) e `--skin` (inclusive
  `--skin light`, `analog01`, `analog`, `teste`, `test`) é aceito por
  compatibilidade sempre selecionando o Analog_01. O skin **Analog_01** usa o
  `background_completo.png` atual (o mesmo embutido em
  `assets/ui3d-Analog_01/faceplate.png`) e o cap `Fader/Fader_0162.png`
  (56x80 px, corpo visível centrado em x≈28,5 px). Os
  knobs vêm das pastas de cor `Knob-preto` (cinza), `Knob-branco`,
  `Knob-vermelho`, `Knob-verde`, `Knob-azul` e `Knob-amarelo` — 100 quadros
  75×74 px — e da pasta nova **`Knob-azul-grande`** (125×125 px, 101 arquivos:
  `0001`/`0002` são totalmente transparentes e os 99 quadros úteis
  `0003..0101` são mapeados linearmente para os 100 quadros lógicos 1..100 do
  knob **MONITOR OUT**, sem cair em quadro vazio). O arquivo
  **`Cores dos knobs.txt`** define a cor de cada controle: `input`, `comp` e
  `demais knobs` = cinza/`Knob-preto`; `HPF` = branco; `eq high` = vermelho;
  `eq mid` = verde; `eq low` = azul; `reverb` = amarelo; `pan` = azul; e, nos
  padrões atuais do master, **COMP do master = azul** (`Knob-azul`),
  **SAT do master = vermelho** (`Knob-vermelho`), **GAIN OUT = azul**
  (`Knob-azul`) e **MONITOR OUT = azul grande** (`Knob-azul-grande`) — o
  arquivo pode sobrescrever com `master comp - <cor>`, `master sat - <cor>`,
  `master gain out - <cor>` e `master monitor out - <cor>` (aceita
  `azul grande`/`azul-grande`; o app lê o arquivo a cada carga/F5 e usa os
  padrões acima se ele faltar).
  O posicionamento dos knobs vem do **`ui_layout.svg`** (legado `areas_clique.svg`): cada controle é
  associado ao seu hitbox (`knob-input-chN`, `knobs-hpf-chN`,
  `knobs-eq-hi/mid/low/comp-chN`, `knobs-reverb/pan-chN`, `knob-reverb-level/time/predelay/tone`,
  `knob-eq-hi-master`, `knob-eq-low-master`, `knob-comp-master`,
  `knob-sat-master`, `knob-gain-out`, `knob-monitor-out`) e o PNG é desenhado
  **centralizado no centro desse hitbox** pelo pivô real do sprite (37,5;36
  nos quadros 75×74 e 63;61 nos quadros 125×125 do `Knob-azul-grande`, não
  mais pelo Bounds do `image_placements.txt` (legado `coordenadas_imagens.txt`)). Controles sem path no SVG
  externo (como o antigo MID do master, o fader master e o medidor L/R no
  layout novo) ficam ocultos; o mapeamento continua valendo pelo SVG embutido
  de fallback. O medidor de saída **OUT** usa o retângulo `output meter` (o id
  traz um espaço inicial no SVG exportado; o parser compara ids sem espaços
  nas pontas) e o display **GR** usa `Limiter Gain reduction`. O medidor
  **Bus Comp** usa dois paths do mesmo SVG:
  `bus-comp-screen` (retângulo de recorte/tela azul, ~148×79 px em
  x≈969..1117, y≈305..384) e `bus-comp-center` (pivô da agulha em
  x≈1044,2, y≈394,9, logo abaixo da tela); o mapeamento lido por F5/restart
  acompanha ajustes finos desses paths. As agulhas dos **VUs** também são
  recortadas pelas caixas `UV-L`/`UV-R` (com pivôs `VU-center-L/R`). O **COMP** dos canais fica visível no espaço
  entre a coluna de LEDs/escala e o rótulo COMP. O botão **Eq IN** usa
  `Eq-in-button/Eq-in-button_{inactive,pressed,active}.png` (32×45 px),
  posicionado pelo Bounds `X=88, Y=324` do `image_placements.txt` repetido
  nas seis colunas visíveis pelo passo dos canais (o mesmo layout serve aos
  dois bancos), e alterna o EQ de 3 bandas de cada
  pista (veja a seção da mesa). O fader também usa o **`ui_layout.svg`**:
  os paths `fader-path-ch1..6` definem o centro X e os limites Y mínimo/máximo
  do **centro do cap** (o cap é desenhado em volta desse centro; topo do path =
  valor 1, base do path = valor 0), com fallback para os trilhos medidos em
  `x≈121,5/273,1/424,7/576,3/727,9/879,4` quando o path não existe; no layout
  novo do Analog_01 não há `fader-path-master` (o master usa GAIN OUT em
  `knob-gain-out`), então o fader master antigo fica oculto; um mapeamento
  antigo/Light com `fader-path-master` (ou o fallback em `1044,8`/curso
  698..916 px) continua funcionando. Os medidores dos canais ficam nos slots
  largos de ~15,9 px; o medidor L/R do master (23,95 px no Light, 29,6 px no
  Analog antigo) é ocultado no Analog_01 atual quando `Meter-Master` não existe
  no SVG.
  Os botões
  **Rec/Mute/Solo** usam os novos sprites externos
  `ch-rec-button/ch-rec-button_*.png` (33×33),
  `ch-mute-button/ch-mute-button_*.png` e
  `ch-solo-button/ch-solo-button_*.png` (33×34), nos estados
  `inactive`/`pressed`/`active`; são posicionados pelas origens medidas no
  fundo atual `x=152/303/455/607/758/910` e `y=704/738/773`
  (Rec/Mute/Solo), com o estado ativo tendo prioridade sobre o pressionado.
  O mesmo conjunto de sprites novos fica embutido em
  `assets/ui3d-Analog_01/ch-*` e é usado no fallback sem a pasta externa
  (o fundo novo já traz os botões quadrados gravados; o sprite cobre o
  recesso para trocar de estado). As pastas antigas
  `rec-button/`, `mute-button/` e `solo-button/` continuam aceitas como
  fallback externo legado, mantendo as origens antigas
  `x=155/307/458/610/761/913`, `y=712/741/770`. No Windows, o skin Analog_01 também
  deixa a **barra de título nativa da janela cinza escuro** (`#303030`)
  (`DwmSetWindowAttribute`: cores de legenda/texto/borda no Windows 11 e modo
  escuro imersivo como fallback no Windows 10); o tema Light esta desativado,
  entao a barra permanece cinza escuro. **Sobrescrita externa:** ao lado do
  `TR-256.exe` (ou na pasta de trabalho), o app procura `skins/Analog_01` (também aceita os nomes legados `skins/teste` e
  `skins/test`). Se a pasta existir, cada PNG/arquivo encontrado nela substitui
  o embutido — o layout bruto do export é aceito (`background.png`/legado
  `background_completo.png`, `ui_layout.svg`/legado `areas_clique.svg`,
  `image_placements.txt`/legado `coordenadas_imagens.txt`, `Cores dos knobs.txt`, `Fader/Fader_0162.png` ou
  `knob-fader.png`, `REW/REW_inactive.png`…, `ch-rec-button/`, `ch-mute-button/`,
  `ch-solo-button/` (ou os nomes legados `rec-button/`, `mute-button/`,
  `solo-button/`), `Eq-in-button/`, `Knob-preto/branco/vermelho/verde/azul/amarelo/`, `Tape/`,
  `comp-meter/`, `knob-*/` ou `knobs/knob-*/`, inclusive os nomes antigos
  `knob-master-com_*`/`knob-rmaster-eq-mid_*`). Arquivos ausentes continuam
  vindo do executável; se a pasta externa não existir (ou faltar a nova
  estrutura), o fallback embutido atualizado continua funcional: fundo novo
  1820×1080, `areas_clique.svg` embutido (legado) para o mapeamento, cap 56×80 e
  19 séries × 100 quadros transparentes de knobs (75×74 px; `MONITOR OUT`
  remapeado de `Knob-azul-grande` 0003..0101). Os nomes novos em inglês são a
  primeira escolha (`background.png`, `side-panel.png`/`Side-Panel.png`,
  `ui_layout.svg`, `image_placements.txt`); os nomes antigos em português ficam
  como fallback legado. O parser de `image_placements.txt` aceita os rótulos em
  inglês `Element:`/`Bounds:`/`Width=`/`Height=` e também os legados
  `Elemento:`/`Largura=`/`Altura=`. Para atualizar
  imagens basta substituir os PNGs e reiniciar; com o app aberto, **F5**
  recarrega os assets, o SVG e `Cores dos knobs.txt` (os caches são
  invalidados) e alternar o skin também relê a pasta externa. As duas artes são embutidas separadamente (`TR256Data` e
  `TR256DataAnalog01`), incluindo a arte do painel lateral
  (`side-panel.png` externo novo ou legado `Painel-lateral.png`) de cada skin; os quadros de tape usam RCDATA IDs 1000+
  no Light e 7000+ no Analog_01, os knobs Analog_01 usam IDs 5000..6899
  (19 séries) e o comp-meter 6900..6929.
- Observações sobre o pacote `export_ui-def/` atual (o que não veio mapeado):
  - `ui_layout.svg` traz **um** hitbox `Rec mute solo-bt-chN` por pista
    (caixa de ~25,64 px do botão de cima), embora o fundo tenha **três**
    botões em relevo por canal; as origens dos sprites novos (33×33/34,
    x = 152/303/455/607/758/910 e y = 704/738/773) foram medidas direto do
    `background_completo.png` atual.
  - o SVG traz **uma** fenda `Meter-Master`, agora alargada no mapeamento para
    23,95 px (o fundo também foi reexportado com a fenda mais larga); o app usa
    o centro 998,995 e coloca os dois bares estéreo L/R de 9 px lado a lado
    dentro dela.
  - os paths `track-name-1..6` do SVG foram reexportados e agora acompanham os
    recessos claros do fundo atual (`x 53,62..189,01`, `y 68,25..98,07`, etc.);
    o app usa esses valores em `trackNameBounds`.
  - `image_placements.txt` informa largura 102 para **STOP**, mas os PNGs
    exportados `STOP_*.png` têm 103×76 px; o app usa a largura real do bitmap
    (103 px) para alinhar pixel a pixel. As demais teclas têm 102×76 px.
  - não há arquivos para os overlays desenhados pelo próprio app (traços dos
    knobs, segmentos de LED, agulhas de VU, dígitos do contador, glifos REC/M/S,
    waveform/clipes/marcadores, barra superior e conteúdo dos painéis laterais); eles são
    vetoriais no JUCE, não assets faltantes do Blender. Ícones, fontes e sons
    das teclas continuam em `assets/` (fora de `export_ui-def/`).
  - Barra superior: todos os botões e a pílula de BPM são preenchidos em
    **cinza claro** (`#dedede`, hover `#f4f4f4`, pressionado `#c6c6c6`) com
    **texto cinza escuro** (`#333333`) e contorno cinza; todos os botões-ícone
    da barra (metrônomo, fones de ouvido, raio, documento, pasta, exportação,
    **engrenagem** de SETTINGS e **setas curvas** de UNDO/REDO) usam glifos
    vetoriais 18x18 no mesmo cinza escuro dos textos; todos os botões ligados
    (`MONITOR`, `METRÔNOMO` e os painéis `PROJECT`, `LYRICS`, `HACK`, `EXPORT`,
    `SETTINGS`) usam um **preenchimento azul pouco saturado** (`#4f789b`,
    hover `#5b84a6`, pressionado `#436987`) com ícone claro (`#f1f5f8`) e
    contorno cinza escuro neutro (`#3f3f3f`, sem azul no contorno);
    hover/pressionado dos botões desligados e o arrasto do BPM usam cinzas, e o
    mini knob de volume do metrônomo e os pontos de batida ficam em
    cinza/neutro. Um separador vertical de 1 px em cinza claro/escuro com ~22%
    de alfa (y=7..28) fica entre UNDO/REDO e o primeiro ícone de painel (HACK),
    com 16 px de vão total. No **Analog_01** os textos diretos da barra
    (`PROJECT`, nome do projeto e status) ficam em **cinza muito claro**
    (`#ededed`); no **Light** continuam em grafite para contraste sobre o metal
    claro.
  - `image_placements.txt` e `ui_layout.svg` listam só **uma** região
    `comp-meter` para o compressor da pista 1, embora o fundo tenha a coluna de
    LEDs nos seis canais; a exportação externa atual traz 30 quadros de
    `17×74 px` (recorte só dos LEDs, sem os rótulos), e o app posiciona a
    sequência nos seis canais em `X = 76/227/379/531/682/834`, `Y = 485`
    (medido pixel a pixel contra as bases de LED assadas no fundo) e chaveia o
    cinza/fundo do quadro para transparência.
- Janela: abre em ~**1456×864** de conteúdo (escala 0,8; proporção exata do
  fundo), limitada à área útil da tela.
- `TR-256.exe --render-preview saida.png [largura altura] [--skin ...]` gera a
  prévia off-screen; como só Analog_01 está ativo, `--skin` é aceito por
  compatibilidade e sempre gera a prévia no Analog_01.
- `TR-256.exe --skin ...` (qualquer valor, inclusive `light`) é aceito por
  compatibilidade e sempre abre no Analog_01; não há mais seletor INTERFACE
  SKIN no SETTINGS nem troca persistida em `skin.txt`.
- `TR-256.exe --project-folder "D:\pasta\do\projeto"` abre uma pasta de projeto
  específica apenas nesta sessão, sem alterar o último projeto lembrado (útil
  para testes isolados ou uso portátil).

### Arquivo de cores do skin (`colors.json`)

O tema ativo Analog_01 pode ter um arquivo opcional **`colors.json`** na sua
pasta externa (`skins/Analog_01/colors.json`, ao lado do `TR-256.exe` ou na pasta
de trabalho; `cores.json` também é aceito como alias). O arquivo padrão com
todas as cores atuais já acompanha essa pasta; se o arquivo não existir, o
JSON for inválido ou uma chave/cor estiver ausente ou errada, o app usa a cor
padrão compilada em `Theme.h`/`Theme.cpp` sem falhar. **F5** recarrega o
`colors.json` do skin ativo (junto com imagens/SVG/`Cores dos knobs.txt`). A
seção `light` continua aceita no parser apenas para quando o tema Light for
refeito; ela não afeta o Analog_01 ativo.

As chaves descrevem o papel/componente de cada cor, sem nome de cor no
identificador, para que um componente possa usar qualquer cor. O JSON é
dividido em três seções opcionais (qualquer chave pode ser omitida):

- `colours` (compartilhada): `windowBackground`, `panelBackground`, `border`,
  `borderSubtle`, `textPrimary`, `textMuted`, `surfaceInset`, `accentPrimary`
  (destaque principal/gravação), `accentSecondary` (entrada/pan/edição),
  `accentPositive` (tocando/ativo/confirmação), `accentEffect`
  (efeitos/solo/punch), `timelineTick`, `meterTick`.
- `light`: `panelBackground`, `knobHighlight`, `knobShadow`,
  `controlBackground`, `textPrimary`, `textMuted`, `divider`, `displayText`,
  `waveformTrace`, `waveformTrim`, `waveformPunch`, `foreground`.
- `dark` (Analog_01): `displayText`, `displayHighlight`, `waveformTrace`,
  `counterText`, `meterLow`, `meterMid`, `meterHigh`.

Cores aceitam `#RGB`, `#RRGGBB` ou `#AARRGGBB` (também sem `#` ou com prefixo
`0x`), em hexadecimal. Exemplo mínimo:

```json
{
  "colours": { "accentPrimary": "#ff3355", "accentPositive": "#22dd88" },
  "light": { "waveformTrace": "#1b110c" },
  "dark": { "waveformTrace": "#c4a484" }
}
```

Chaves antigas com nome de cor (`coral`, `blue`, `green`, `orange`, `cream`,
`displayGreen`, `counterRed`, `meterGreen` etc.) continuam aceitas como alias
para não quebrar arquivos já existentes; quando a chave descritiva e o alias
aparecem juntos, a descritiva prevalece. O arquivo padrão e a documentação
usam apenas as chaves descritivas.

O arquivo controla as cores do tema (waveform/displays, acentos, contador,
medidores, fundos/painéis e textos definidos em `Theme.h`); a arte 3D/PNGs,
sprites de transporte e as cores das pastas de knobs
(`Cores dos knobs.txt`) continuam vindo dos próprios assets do skin. O
`colors.json` é só de aparência: não entra no `.rec`, undo/redo, áudio nem
exportação.

---

## Requisitos e compilação (Windows 11)

- **Visual Studio 2026** com o workload *Desenvolvimento para desktop com C++*
  (MSVC 14.52, Windows 11 SDK, CMake 4.3 — este vem com o VS).
- **JUCE 9.0.7** em `third_party/JUCE`. Nesta máquina foi criada uma **junção**
  (`mklink /J third_party\JUCE D:\...\Gravador\third_party\JUCE`) apontando
  para a cópia já existente no projeto Gravador; alternativamente:
  ```powershell
  git clone --depth 1 --branch 9.0.7 https://github.com/juce-framework/JUCE.git third_party/JUCE
  ```
- O CMake não está no PATH por padrão; use o caminho completo (ou um Developer
  PowerShell):

```powershell
$cmake = "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
& $cmake --preset windows-vs2026
& $cmake --build --preset windows-vs2026-release
& ".\build\windows-vs2026\bin\TR-256.exe"
```

- Prévia sem abrir janela:
  `& ".\build\windows-vs2026\bin\TR-256.exe" --render-preview preview.png 1820 1080`
- Autoteste do metrônomo (gera `metronome-selftest.txt` com os tempos
  encontrados e a grade esperada, sem precisar de dispositivo de áudio):
  `& ".\build\windows-vs2026\bin\TR-256.exe" --metronome-selftest`
- Autoteste do piano virtual sintetizado (gera `piano-selftest.txt` com
  picos/OK-FAIL de nota, release, sustain CC64, velocity, acorde, voice
  stealing e All Notes Off, sem precisar de dispositivo de áudio):
  `& ".\build\windows-vs2026\bin\TR-256.exe" --piano-selftest`
- Autoteste dos instrumentos sampleados melódicos (gera `sampled-selftest.txt`
  com decodificação dos packs, piano/baixo, camadas de velocidade, sustain,
  release e fallback transposto do baixo, sem precisar de dispositivo de áudio):
  `& ".\build\windows-vs2026\bin\TR-256.exe" --sampled-selftest`
- Autoteste dos instrumentos de bateria GM (gera `drums-selftest.txt` com
  decodificação dos 5 packs de bateria, roteamento das notas GM por instrumento,
  one-shot sem corte no Note Off, camadas de velocidade, round-robin, choke do
  hi-hat e padrão de bateria completa nos cinco instrumentos, sem dispositivo de
  áudio): `& ".\build\windows-vs2026\bin\TR-256.exe" --drums-selftest`
- Autoteste da edição de clipes (gera `clips-selftest.txt` com snap ao grid,
  mover/aparar preservando o mapeamento de origem, fatiar, duplicar, desvio de
  compassos ocupados, limites entre clipes vizinhos e a seção `[Channel colours]`
  com as 12 cores predefinidas distintas/nomeadas, mapeamento legado das
  pistas 1..12 para os índices 0..11, clamp de índices, round-trip/legado de
  `channelColour` no `.rec`, `[Channel order]` com a identidade `file` do WAV
  base acompanhando a troca de posição e `[12 channels]` validando os dois
  bancos de 6, os padrões `Ch 1`..`Ch 12`/`Pista 1`..`Pista 12`.wav/cores
  0..11, a migração de projeto schema 5 com 6 pistas e a seção
  `[Delay sync settings]` (defaults, round-trip, clamp de `ampDelaySync`/
  `ampDelayDivision` e mapa BPM->ms), `[Amp insert]` (default/round-trip de
  `ampInsert` e migração de fontes AMP legadas schema 4/7), `[Clip gain]`
  (default 0 dB, clamp ±24 dB, round-trip de `clips[].gainDb` no schema 9,
  legado schema 8 sem `gainDb` = 0 dB, preservação em fatiar/duplicar) e
  `[Project templates]` (asTemplate mantém canal/master/reverb/BPM e limpa
  áudio/clipes/camadas/durações/trim/letras, desarma as pistas e faz round-trip
  JSON) e `[Grid persistence]` (`gridEnabled` padrão false, round-trip no schema
  10, legado schema 9 = false, template zera), sem dispositivo de áudio):
  `& ".\build\windows-vs2026\bin\TR-256.exe" --clips-selftest`
- Autoteste do simulador de amplificador (gera `amp-selftest.txt` com os
  quatro modelos, bypass, filtro de gabinete, ganho/master/treble/bass, DC, helper de soma mono do insert
  blocker e valores finitos, alem dos racks pos-amp CHORUS/DELAY: mix zero, toggles
  ON/OFF, modulacao/estereo, DEPTH/RATE do chorus, TIME 60..900 ms (L/R +60 ms),
  FDBK, TONE, ecos em 260/320 ms, sincronizacao do delay ao metronomo
  (1/8 a 120 BPM = 250 ms em L/R sem +60 ms; 1/4 a 120 BPM = 500 ms; 1/8 a
  60 BPM = 500 ms), reset e mixes padrao, sem dispositivo de audio):
  `& ".\build\windows-vs2026\bin\TR-256.exe" --amp-selftest`
- Autoteste do afinador (gera `tuner-selftest.txt` com silencio, tons sinteticos
  em 48 e 44,1 kHz, harmonicos, desvio de +17 cents, entrada muito baixa e
  nomes cientificos, sem dispositivo de audio):
  `& ".\build\windows-vs2026\bin\TR-256.exe" --tuner-selftest`
- Para rodar um autoteste ou uma instância de teste ao lado de um TR-256 já
  aberto, acrescente `--allow-multiple` (sem essa opção o app continua com
  instância única).
- Build de Debug: `& $cmake --build --preset windows-vs2026-debug`.

---

## Como usar (fluxo típico)

1. Conecte a interface, abra o **TR-256**. O app reabre a última pasta de projeto
   (ou `Documentos/TR-256/My Project`) e restaura as pistas. Clique em
   **PROJECT** (barra superior) para abrir o painel de projetos: ali dá para trocar
   a pasta-base da biblioteca (**CHANGE FOLDER**), clicar num projeto da lista
   para abri-lo/trocar de projeto e digitar um nome + **NEW PROJECT** para criar
   um projeto novo dentro dessa pasta.
2. Confira o dispositivo em **ÁUDIO**. No exemplo desta máquina: ASIO,
   Universal Audio Volt, 44,1 kHz, 512 spf.
3. Para gravar a primeira pista: clique em **GRAVAR** na pista desejada
   (o botão acende em coral) e ajuste a fonte no badge ao lado do nome
   (`IN1`/`IN2`/`IN1+2` em **INPUTS**, `PIANO`/`S.PIANO`/`S.BASS` em
   **INSTRUMENTS** ou `KICK`/`SNARE`/`HI-HAT`/`TOMS`/`CYMBAL` em **DRUMS** no
   menu dropdown que abre ao clicar no badge). Pressione **REC** (ou `R`).
   Ajuste **ENTRADA** para ouvir o nível de monitoração; os LEDs da pista e os
   VUs mostram a saída. Pressione **STOP** ou **REC**/`R` para finalizar (o WAV
   é salvo em seguida). Para tocar/gravar pelo controlador MIDI USB, escolha
   `PIANO` (piano sintetizado), `S.PIANO` (piano sampleado) ou `S.BASS` (baixo
   sampleado) no menu **INSTRUMENTS** do badge, confira o dispositivo em **SETTINGS → MIDI INPUT** (ou
   deixe no automático) e toque as teclas: o áudio do instrumento é monitorado
   e gravado como qualquer outra entrada. Para uma **bateria completa**, use o
   menu **DRUMS** e arme cinco pistas com `KICK`, `SNARE`, `HI-HAT`, `TOMS` e
   `CYMBAL`: o mesmo fluxo MIDI toca os cinco instrumentos separados no mapa GM
   e cada pista grava o seu (a sexta pista fica livre). Para guitarra ou baixo,
   escolha a fonte normalmente (o grupo **AMPS** não existe mais no badge) e
   abra o painel **HACK** no botão da barra superior: na linha **INPUT**,
   ao lado de **IN 1**/**IN 2** (metade esquerda), clique em **HACK OFF** para
   virar **HACK ON** (metade direita; o status mostra `HACK: CLEAN`/`CRUNCH`/
   `LEAD`/`BASS`); o insert vale para
   qualquer fonte, inclusive `S.PIANO`/`S.BASS` e bateria sampleada, o WAV é
   gravado cru e o amp entra na monitoração, no playback e no export (re-amp
   não destrutivo - veja a seção do insert AMP acima).
4. Para overdub: deixe a pista armada e pressione **PLAY** (ou `R` a partir
   da posição desejada). As outras pistas tocam e a pista armada grava ao vivo
   no ponto do playhead. Use o clique na waveform ou REW/FFW para posicionar.
   Se a pista já tiver gravação, o **REC sem punch** também é não destrutivo e
   **substitui o trecho gravado**: a take vai para uma nova camada superior
   (a base e as camadas anteriores não são sobrescritas), os clipes antigos são
   divididos nos limites do trecho e o novo clipe cobre o meio com crossfade de
   10 ms, mantendo o áudio antigo guardado embaixo; só uma pista vazia grava na
   camada base. Para um **punch com pontos definidos**, arme **PUNCH IN** e
   **PUNCH OUT** (ou só um deles), deixe a pista armada e pressione **REC**: a
   nova take vai para uma camada de cima e substitui o segmento capturado, com
   o áudio antigo guardado embaixo. Ative **SOLO** na pista para ver os clipes
   em uma única linha (peças antigas + take nova no lugar do trecho, sem takes
   empilhados); arraste ou delete o clipe novo para revelar o áudio antigo.
5. Ajuste a mixagem pelos knobs/faders; tudo é aplicado ao vivo e salvo no
   `.rec`. **MUDO**/**SOLO** ajudam a isolar pistas.
6. **EXPORTAR** gera `Mix/<projeto> (mix).wav`. Para apagar/importar áudio de uma
   pista, clique com o **botão direito** no nome dela.

> Com **MONITOR** ligado e caixas abertas pode haver realimentação; use fones ou
> baixe o fader master / **GAIN OUT** / **MONITOR OUT**.

### Formato do `.rec` (exemplo resumido)

```json
{
  "format": "TR256Project",
  "schemaVersion": 10,
  "name": "Meu Projeto",
  "sampleRate": 44100.0,
  "bitDepth": 24,
  "channels": 2,
  "master": { "eqHigh": 0.5, "eqMid": 0.5, "eqLow": 0.5,
              "compThreshold": 0.3, "compMakeup": 0.4,
              "saturation": 0.35, "fader": 0.72 },
  "reverb": { "level": 0.4, "time": 0.55, "preDelay": 0.3, "tone": 0.6 },
  "metronome": { "enabled": false, "bpm": 120.0, "volume": 0.8 },
  "trimStart": 0.0,
  "trimEnd": 0.0,
  "gridEnabled": true,
  "lyrics": "Letra da música e anotações...",
  "notes": "",
  "tracks": [
    { "index": 1, "name": "VIOLÃO", "file": "Pista 1.wav",
      "sampleRate": 44100.0, "bitDepth": 24, "channels": 2,
      "durationSeconds": 5.0,
      "layers": [ { "index": 1, "file": "Pista 1 camada 1.wav", "offsetSeconds": 2.0 } ],
      "clips": [ { "start": 0.0, "end": 5.0, "fullStart": 0.0, "fullEnd": 5.0,
                   "sourceStart": 0.0, "layer": 0, "gainDb": 0.0 },
                 { "start": 2.0, "end": 4.0, "fullStart": 2.0, "fullEnd": 4.0,
                   "sourceStart": 2.0, "layer": 1, "gainDb": 3.0 },
                 { "start": 5.0, "end": 7.0, "fullStart": 5.0, "fullEnd": 7.0,
                   "sourceStart": 0.0, "layer": 0, "gainDb": 0.0 } ],
      "parameters": { "inputGain": 0.5, "highPass": 0.0,
                      "eqHigh": 0.5, "eqMid": 0.5, "eqLow": 0.5,
                      "compAmount": 0.3, "reverbSend": 0.2, "pan": 0.5,
                      "fader": 0.7, "mute": false, "solo": false,
                      "inputSource": 0, "channelColour": 0,
                      "ampGain": 0.45, "ampBass": 0.5, "ampMid": 0.5,
                      "ampTreble": 0.5, "ampPresence": 0.5, "ampMaster": 0.6,
                      "ampInsert": false, "ampCab": true, "ampBypass": false,
                      "ampModel": 0, "ampInput": 0,
                      "ampChorusOn": true, "ampChorus": 0.30,
                      "ampChorusRate": 0.0714, "ampChorusDepth": 0.75,
                      "ampDelayOn": true, "ampDelay": 0.20,
                      "ampDelayTime": 0.2381,
                      "ampDelaySync": false, "ampDelayDivision": 3,
                      "ampDelayFeedback": 0.40, "ampDelayTone": 0.5441 } }
  ]
}
```

Valores são as posições normalizadas dos controles (0..1); o mapeamento para
ganho/dB/Hz está em `Source/Audio/MixSettings.h`. Em `inputSource`,
`0`=IN1, `1`=IN2, `2`=IN1+2 (estéreo), `3`=PIANO (piano virtual sintetizado),
`4`=S.PIANO (piano sampleado), `5`=S.BASS (baixo sampleado), `6`=KICK,
`7`=SNARE, `8`=HI-HAT, `9`=TOMS e `10`=CYMBAL (instrumentos de bateria GM). O
insert de amplificador é independente da fonte (`ampInsert` liga/desliga, com
`ampModel` `0`=CLEAN, `1`=CRUNCH, `2`=LEAD, `3`=BASS na monitoração, no playback
e no export); campos opcionais por pista `ampInsert`, `ampModel`,
`ampGain`, `ampBass`, `ampMid`, `ampTreble`, `ampPresence`, `ampMaster`,
`ampCab`, `ampBypass`, `ampInput`, `ampChorusOn`, `ampChorus`, `ampChorusRate`,
`ampChorusDepth`, `ampDelayOn`, `ampDelay`, `ampDelayTime`, `ampDelaySync`,
`ampDelayDivision`, `ampDelayFeedback` e `ampDelayTone`; ausentes em
projetos antigos assumem os
padrões). Em projetos antigos (schema 4..7), `inputSource` 11..14 (AMP/legado)
são convertidos ao abrir para `ampInsert = true`, `inputSource = ampInput`
(IN1/IN2) e `ampModel` (0..3). `channelColour` (0..11) escolhe uma das 12 cores predefinidas do
badge do canal e dos clipes no Solo (`0`=Green, `1`=Blue, `2`=Aqua, `3`=Coral,
`4`=Mint, `5`=Sky, `6`=Orange, `7`=Yellow, `8`=Violet, `9`=Pink, `10`=Cyan,
`11`=Cream); ausente em projetos antigos usa o indice da pista (0..5), mantendo
as cores padrao anteriores.
Em `clips`, `layer` é o índice da camada (0 = base `Pista N.wav`; 1, 2, ... =
camadas de punch listadas em `layers`, com `offsetSeconds` = posição temporal
do sample 0 do arquivo da camada). Em cada instante, a maior camada cujo clipe
cobre o tempo é a única tocada/exportada; as demais ficam guardadas por baixo.
`sourceStart` é a posição na camada que toca em `start` (o mapeamento é
`sourceStart + (t - start)`): em clipes normais é igual a `start`; clipes
movidos ou duplicados mantêm/ajustam esse valor para tocar o mesmo áudio no
novo local sem alterar o WAV da camada. A linha do tempo pode passar da duração
do WAV da camada quando um clipe duplicado cobre um trecho além dele (o motor
lê o áudio da origem pelo `sourceStart`). Projetos schema 1 (sem
`layers`/`layer`), schema 2 (sem `sourceStart`), schema 3 (sem os campos do amp) e schema 4 (amp em 11..14 convertido para AMP + ampModel) carregam com os padrões
compatíveis (camada 0 e `sourceStart = start`).

---

## Estrutura do código

```
CMakeLists.txt / CMakePresets.json   build JUCE + BinaryData (fontes Rubik, cliques, ícone, arte 3D Analog_01 + Light dormente e packs de samples; RCDATA dos tapes)
assets/
  samples/piano.pack                 piano sampleado Salamander Grand Piano V3 (CC-BY 3.0; 180 amostras/zonas: 30 notas × 6 velocidades, mono 16-bit 48 kHz FLAC, caudas limitadas a 6 s, ~14,4 MB, embutido via BinaryData)
  samples/bass.pack                  baixo sampleado CC0 Finger Bass YR (12 amostras/zonas, mono 16-bit 32 kHz FLAC, ~0,8 MB, embutido via BinaryData)
  samples/kick.pack                  bateria GM Drums: KICK 35/36 usando Kick_v1..v5 (5 amostras/10 zonas, mono 16-bit 44,1 kHz FLAC, ~0,31 MB)
  samples/snare.pack                 bateria GM Drums: SNARE 37/38/40 (14 amostras/14 zonas, 44,1 kHz, ~0,75 MB)
  samples/hihat.pack                 bateria GM Drums: HI-HAT 42/44/46 (8 amostras/8 zonas, 44,1 kHz, ~0,86 MB)
  samples/toms.pack                  bateria GM Drums: TOMS 41/43/45/47/48/50 (9 amostras/18 zonas, 44,1 kHz, ~0,73 MB)
  samples/cymbals.pack               bateria GM Drums: CYMBAL 49/51/52/53/55/57/59 (10 amostras/14 zonas, 44,1 kHz, ~1,87 MB)
  samples/CREDITS.txt                créditos, proveniência, alterações e licenças (CC-BY 3.0 do piano; CC0 1.0 do baixo; WAVs originais da pasta Drums em Arquivos Multitrack/Samples/Drums)
  fonts/Rubik-{Regular,Medium,SemiBold}.ttf   embutidas via BinaryData
  fonts/DigitalDisplay.ttf            fonte digital do contador (de digital_display/, embutida via BinaryData)
  transport-sounds/click-{press,release}.wav  embutidos via BinaryData
  transport-sounds/roll.wav          som de rolo REW/FFW (cópia de Som_Rolo.wav, 3,625 s estéreo 44,1 kHz, embutido via BinaryData; um Som_Rolo.wav externo na pasta de trabalho/executável tem prioridade)
  icon/tr256icon.png                   ícone do app (256x256, embutido via BinaryData e usado na janela)
  icon/tr256.ico                       ícone multi-resolução (16..256) embutido no executável via TR256.rc
  icon/tr256icon-1024.png              fonte rasterizada do ícone (1024x1024, carretel laranja sobre tile escuro)
  icon/TR256.rc                        recurso Windows IDI_TR256_ICON do executável/Explorer
  ui3d/faceplate.png                 fundo 3D completo do Blender (1820x1080, sem recorte)
  ui3d/fader.png                     cap 3D do fader (63x89, de export_ui-def/Fader/Fader_0162.png com alfa)
  ui3d/tape/Tape_0001..0139.png      139 quadros da animação dos carretéis (628x391, embutidos como RCDATA)
  ui3d/{rew,stop,play,pause,ffw,rec}_{inactive,pressed,active}.png  estados das teclas 3D do skin Light
  ui3d-Analog_01/faceplate.png       fundo 3D atual do skin Analog_01 (1820x1080; externo novo `background.png`/legado `background_completo.png`)
  ui3d-Analog_01/areas_clique.svg    mapeamento SVG atual do Analog_01 embutido como fallback legado (externo novo `ui_layout.svg`)
  ui3d-Analog_01/fader.png           cap 3D do fader Analog_01 (56x80, de Fader/Fader_0162.png com alfa)
  ui3d-Analog_01/tape/Tape_0001..0139.png  139 quadros legados da animação dos carretéis (RCDATA IDs 7000+)
  ui3d-Analog_01/knobs/<19 séries atuais>/<série>_0001..0100.png  19 séries × 100 quadros de knobs 75×74 (MONITOR OUT 125×125 remapeado de Knob-azul-grande 0003..0101; RCDATA IDs 5000..6899; fallback quando a pasta externa não está presente)
  ui3d-Analog_01/comp-meter/comp-meter_0001..0030.png  30 quadros do comp-meter Analog_01 (17x74, RCDATA IDs 6900..6929)
  ui3d-Analog_01/{rew,stop,play,pause,ffw,rec}_{inactive,pressed,active}.png  estados das teclas 3D do skin Analog_01
  ui3d-Analog_01/lyrics_panel.png    arte Painel-lateral reutilizada no painel lateral do skin Analog_01
  ui3d-Analog_01/ch-{rec,mute,solo}-button/ch-*_{inactive,pressed,active}.png  sprites novos Rec/Mute/Solo dos canais Analog_01 (33×33/34, embutidos via BinaryData)
export_ui-def/                       export do Blender do skin Light (background_completo.png 1820x1080, coordenadas_imagens.txt, areas_clique.svg, Fader/, Tape/, estados dos botões)
export_ui-teste/                     export original do skin Analog_01 (background_completo.png 1820x1080, knob-fader.png 69x100, areas_clique.svg/coordenadas_imagens.txt, 17 pastas knob-* com 100 quadros cada, comp-meter/ com 30 quadros, botões e 139 quadros de Tape/)
gravador-6-pistas-v3.html            referência visual original
preview.png                          prévia renderizada do skin Light
preview-Analog_01.png                prévia renderizada do skin Analog_01
Source/
  Main.cpp                           JUCEApplication + MainWindow/DocumentWindow com foco inicial forcado no Windows (`toFront(true)` + `forceWindowToForeground`: AttachThreadInput/ShowWindow/BringWindowToTop/SetForegroundWindow/SetFocus apos `setVisible(true)` e o tema da barra de titulo, sem always-on-top), `activeWindowStatusChanged` devolve o foco do teclado ao conteúdo quando a janela é reativada (sem roubar foco de modal), `updateWindowForContentAspect` redimensiona e recentraliza a janela na área útil do monitor ao abrir/fechar painéis laterais, janela com proporção travada, --render-preview, --skin (compat; sempre Analog_01), --metronome-selftest, --piano-selftest, --sampled-selftest, --drums-selftest, --clips-selftest, --amp-selftest, --tuner-selftest
  MainComponent.h/.cpp               Stage 1820x1080, skin fixo Analog_01 (Light dormente), atualização de UI sincronizada ao vblank do monitor (`VBlankAttachment`, com timer de 60 Hz como fallback), projeto, autosave, histórico undo/redo (até 50 passos, Ctrl+Z/Ctrl+Y; takes de gravação/overdub e punch com snapshot de áudio base/camadas + clipes/parâmetros/letras/nomes/BPM-volume, preservando SOLO/MUTE/GRAVAR/EQ IN/IN-OUT/PUNCH/GRID/fit e metrônomo on/off; persistido por projeto em `History/undo-history.json` + `History/audio/<hash>.wav`, recarregado ao abrir, gravado no autosave/undo/redo/fim de take/fechamento e podado por hash), biblioteca de projetos (painel lateral, scan de subpastas, criar/trocar/apagar com confirmação e Backups, templates em `<pasta-base>/Templates/*.rectpl` com SAVE/DELETE e criação de projeto a partir do template selecionado), comandos, atalhos (incluindo `;` para `[--]` e `/` para GRID), REC durante a gravação finaliza a take e continua em PLAY (`finishRecordingKeepPlaying`), PAUSE/Espaço finalizam a take e pausam o playback (`finishRecordingFromTransport(true)`), STOP/Esc param e voltam a 0, ao finalizar take chama `splitClipsAtTime` nos limites capturados antes de adicionar o clipe novo (substituição não destrutiva em linha única, peças esquerda/meio/direita), IN/OUT/PUNCH IN/PUNCH OUT, clipes/Solo (mover, aparar, fatiar, duplicar, deletar, clip gain por Ctrl+arraste com preview ao vivo e commit undo/redo via `handleClipGainChanging`/`handleClipGainChanged`), snapshots de mixagem A/B da sessão (`mixSnapshots`/`activeMixSlot`; edições atualizam o slot ativo; resetam ao abrir projeto), bypass global `parameters.mixBypass` e restauração de foco do teclado no timer de 60 Hz (Windows: se o HWND está em primeiro plano e não há componente JUCE focado, chama `grabKeyboardFocus()`)
  AppInfo.h
  Audio/
    MixSettings.h                    structs normalizados + mapeamentos (trim, fader, dB, Hz...); `MixSnapshot::bypass` transiente (BYPASS global, fora dos snapshots A/B); divisoes do delay sincronizado (`numDelaySyncDivisions=8`: 1/16, 1/8T, 1/16D, 1/8, 1/4T, 1/8D, 1/4, 1/2; default 3=1/8) e helpers `delaySyncTimeMsFor`/`delaySyncDivisionName`/normalizacao do knob
    Parameters.h                     Parameters/TrackParameters com std::atomic (UI -> áudio)
    MixProcessor.h/.cpp              12 channel strips + reverb + master (EQ, comp, saturação, limiter); com `ampInsert` ativo e sem bypass o insert é mono (lei de pan mono) mas passa L/R separados para preservar a largura estéreo do chorus/delay pós-amp; com insert off ou bypass o L/R natural da fonte é preservado; `snapshot.bypass` (BYPASS global da mix) pula HPF/EQ/comp de canal, reverb, EQ/comp/sat/limiter do master e zera os medidores de redução, mantendo faders/pans/mute/solo/input trim e o fader master; `trackReductionDb[t]` grava 0 quando a pista não está audível (MUTE ou silenciada por SOLO de outra pista) ou em bypass para apagar os LEDs de redução de ganho do canal
    Metronome.h/.cpp                 metrônomo: agendamento por amostra na linha do tempo + clique sintetizado
    Clip.h                           TrackClip (região + camada em segundos, full bounds, sourceStart e gainDb não destrutivo em dB, faixa -24..+24 dB, com helpers clamp/linear/normalizado/texto) e TrackLayerInfo (camada de punch: índice, arquivo, offset)
    ClipEditing.h/.cpp               edição pura de clipes: grid/snap ao compasso, mover, aparar, fatiar, duplicar, `splitClipsAtTime` (divide clipes que cruzam um instante em esquerda/direita preservando source/full/gainDb para a substituição não destrutiva por take), mapeamento timeline→origem e limites entre vizinhos da mesma camada
    TrackAudio.h/.cpp                buffer em chunks (16 384), leitura/escrita RT, resample, WAV load, picos, clearRange, clone profundo para snapshots de undo/redo
    Tuner.h/.cpp                     detector cromatico do afinador do painel AMP: decimacao boxcar para ~12 kHz + YIN (CMNDF) sobre ~170 ms, faixa ~30..1500 Hz, nota MIDI/cientifica + cents + confianca + RMS; sem estado e sem alocacao no audio
    VirtualPiano.h/.cpp              piano sintetizado embutido (juce::Synthesiser + vozes aditivas, 20 vozes, sustain CC64, fonte PIANO)
    AmpSim.h/.cpp                     simulador de amp insert por pista (4 modelos CLEAN/CRUNCH/LEAD/BASS, drive/saturacao assimetrica, DC blocker, tone stack de 4 bandas, cab HP+LP, bypass/master, processStereoSum L+R->mono; sem alocacao no callback)
    AmpPostFx.h/.cpp                  dois racks pos-amp em serie e in-place: chorus (enable, rate 0,1..5 Hz, depth 0..6 ms, mix 0..1; delay modulado 12 ms, LFO em 90° L/R) + delay estereo (enable, tempo 60..900 ms com +60 ms no R no modo livre; `delaySync` trava no BPM/divisao do metronomo com mesmo tempo em L/R; feedback 0..0,9, tone 0,8..8 kHz no caminho de feedback, mix 0..1); parametros e enables suavizados por bloco, buffers fixos 8192/131072 por canal, reset O(1), sem alocacao no callback
    SampledInstrument.h/.cpp         instrumento sample-based leve (packs TR256PK1 em FLAC: Salamander Grand Piano V3 180 zonas/6 velocidades, Finger Bass YR 12 zonas e bateria Drums 46 amostras/64 zonas/5 packs; amostras em int16; modo melódico com pitch-shift, interpolação cúbica, velocity, sustain CC64 e release; modos drums/hiHat one-shot com round-robin aleatório por camada de velocidade e choke de hi-hat aberto; sem alocação no callback)
    AudioEngine.h/.cpp               dispositivo (ASIO/WASAPI/DS), callback RT, MIDI In + buffers dos 8 instrumentos (PIANO/S.PIANO/S.BASS/KICK/SNARE/HI-HAT/TOMS/CYMBAL), `emptyProjectTimelineSeconds = 8.0` (projetos sem áudio/clipes ainda tocam/exportam 8 s de silêncio para testar metrônomo/grid), insert AMP por pista independente da fonte (`ampInsert`; captura crua + AmpSim + AmpPostFx na monitoracao/playback, pulados quando `snapshot.bypass` esta ligado; modelos CLEAN/CRUNCH/LEAD/BASS; BPM do metronomo passado ao delay sincronizado por bloco), tap de entrada crua para o afinador (`copyLatestTunerInput`, anel de 65.536 amostras/canal, try-lock), `finishRecordingKeepPlaying` encerra a captura mantendo `TransportState::playing` sem seek (REC durante take vira punch-out para PLAY; `stop()` continua parando e voltando a 0), camadas por pista (base + punch em WAVs pr?prios), resolu??o da camada mais alta por clipe (mapeamento sourceStart/dura??o incluindo fins de clipe em playback, picos e export, com crossfade de 10 ms nas bordas dos clipes de punch em camadas superiores, clip gain `clips[].gainDb` aplicado em `resolveTrackBlock`/`computeTrackPeaks` via `clipGainLinearForDb`), transporte, range IN/OUT, punch-in pr?-roll/punch-out por amostra, MONITOR OUT atenuador (m?x. 0 dB) suavizado e com teto -0,1 dBFS s? na sa?da ao vivo, cliques e som de rolo REW/FFW em loop (Som_Rolo.wav externo ou roll.wav embutido), save em thread, snapshots de ?udio (clone/substitui??o de camadas) e grava??o/remo??o de WAVs com backup em Backups para undo/redo; ordem dos canais: `baseFileNames` (identidade `Pista N.wav` viaja com o canal), `set/getTrackBaseFileName`, `swapTrackSlots` (troca audio, camadas, clipes e nome base sob lock, resetando amp/FX) e `reorderTracksByBaseFiles` para undo/redo
    Exporter.h/.cpp                  MixdownExporter: render offline pelo mesmo MixProcessor (respeita IN/OUT; nao aplica MONITOR OUT; aplica por pista o insert AmpSim + AmpPostFx numa copia antes do MixProcessor, pulando o insert quando `snapshot.bypass` esta ligado, recebendo o BPM atual para o delay sincronizado, com o WAV cru preservado; fades de 5 ms); StemExporter: 12 stems por pista (sem processamento de canal, mas com clips/camadas e clip gain resolvidos por `readTracksBlock`, 24-bit estereo, mesmo comprimento = timeline completa com silencio, escrita em .part e troca atomica no fim)
    ProjectState.h/.cpp              leitura/escrita do .rec (TR256Project schema 10, `asTemplate(nome)` gera template sem áudio/clipes/camadas/trim/letras/grid e com pistas desarmadas, trimStart/trimEnd, gridEnabled (schema 10; default false), lyrics como espaço único de letras/anotações e notes legado mesclado ao abrir, clips com layer/sourceStart/gainDb (schema 9; default 0 dB, clamp ±24 dB) e layers de punch, channelColour por pista (0..11, padrão = índice da pista), campos do amp (ampInsert/ampModel/ampGain/ampBass/ampMid/ampTreble/ampPresence/ampMaster/ampCab/ampBypass/ampInput/ampChorusOn/ampChorus/ampChorusRate/ampChorusDepth/ampDelayOn/ampDelay/ampDelayTime/ampDelaySync/ampDelayDivision/ampDelayFeedback/ampDelayTone), parâmetro eqEnabled por pista; compatível com schemas 1..9 (inputSource 11..14 legado vira ampInsert=true + inputSource=ampInput; sem gridEnabled = false); nomes padrão de pista `Ch 1`..`Ch 12` para projetos novos e pistas sem nome (projeto antigo de 6 pistas carrega canais 7..12 nos padrões); monitorOut não faz parte do projeto, é preferência global em appData); `file` = identidade do WAV base do canal (acompanha a ordem dos canais sem renomear arquivos)
    Transport.h
  UI/
    Theme.h/.cpp                     paleta escura dos paineis + paleta clara do redesign (metal, tinta, visor laranja) e acentos com contraste em superficie clara; cores mutaveis em runtime e loader de `colors.json` (secoes `colours`/`light`/`dark`, chaves descritivas sem nome de cor com aliases legados, hex `#RGB`/`#RRGGBB`/`#AARRGGBB`) com reset para os padroes e fallback de chaves/arquivo invalido
    Skin3D.h/.cpp                    canvas 1820x1080 (+441 do painel lateral quando aberto), coordenadas dos layouts Light (zigue-zague) e Analog_01 (knobs 3D atuais: `ui_layout.svg` externo ou embutido + pastas de cor lidas de `Cores dos knobs.txt`, incluindo `Knob-azul-grande` 125×125 mapeado de 0003..0101, faders pelo `fader-path-ch1..6`/`fader-path-master`, medidor Bus Comp `bus-comp-screen`/`bus-comp-center`, display `Limiter Gain reduction`, telas/pivôs dos VUs `UV-L`/`UV-R`/`VU-center-L/R`, pivôs reais dos sprites 75×74/125×125), paleta de 12 cores de canal (`channelColourForIndex`/`channelColourNameForIndex`, indices 0..11; `clipColourForTrack` delega para 0..11; as seis coordenadas de layout são reaproveitadas por banco), skin fixo Analog_01 (Light dormente; setActiveSkin forca Analog_01), recarga de `colors.json` do skin em `setActiveSkin`/`reloadExternalAssets` (F5), carga das imagens embutidas (2 faceplates, SVG do Analog_01, painel lateral `side-panel.png`/`Painel-lateral.png` de cada skin, caps, botões, tape, knobs/comp-meter) com sprites transparentes e separação dos recursos RCDATA; nomes externos novos `background.png`, `side-panel.png`, `ui_layout.svg`, `image_placements.txt` (legados `background_completo.png`, `Painel-lateral.png`, `areas_clique.svg`, `coordenadas_imagens.txt` também aceitos); cache completo dos 139 quadros de tape (`TapeFrameCache`, limpo por geração no F5) com pré-carregamento em thread de baixa prioridade
    Widgets.h/.cpp                   Knob (Light: traço curto em grafite; Analog_01: quadro da sequência exportada de 100 imagens conforme o valor), Fader com cap 3D (geometria por skin e curso opcional pelo `fader-path-*`), BusCompMeter (agulha do medidor Bus Comp do master Analog_01, recortada por `bus-comp-screen` e pivotada em `bus-comp-center`, 0..20 dB calibrada pelos ticks impressos 0/4/8/12/16/20 dB), LimiterGrMeter (barra vertical de 12 LEDs vermelhos, 0..12 dB, acendendo de cima para baixo no display `GR` do limiter), OutputMeter (medidor de saída estéreo L/R de duas colunas × 12 segmentos verde/amarelo/vermelho na fenda `output meter` do Analog_01), LedMeter (laranja no Light; verde/amarelo/vermelho no Analog_01), GrLeds (4 pontos no Light/master legado; sequência comp-meter de 30 quadros nos canais Analog_01 calibrada em 3/6/10/14/20 dB), MarkerButton (pílula escura sobre laranja, contorno dark ou estilo neutro creme/cinza nos painéis laterais), ChannelBankButton (seta larga 46x16 dentro da base do canal, y lógico 922..938, na primeira/última coluna para trocar banco 1-6/7-12, com hover/pressed e estado desabilitado), MiniToggleButton, EqInButton (sprites externos `Eq-in-button` para ligar/desligar o EQ de 3 bandas por pista), InlineName, InputBadge (azul escurecido no Light / verde de display no Analog_01; dropdown de fonte com 11 opcoes: chevron, menu INPUTS/INSTRUMENTS/DRUMS com dicas de notas GM, sem grupo AMPS, item marcado)
    TrackStrip.h/.cpp                overlay da pista sobre a coluna 3D (8 knobs por skin, fader 698..916 ou `fader-path-chN` do SVG limitando o centro do cap, medidor no recesso claro de 18 px, M/S/rec nos 3 recessos medidos, botão Eq IN no Bounds X=88,Y=324, numero da pista em quadrado arredondado 18x18 do numero do canal como componente clicavel `ChannelColourBadge` que abre o callout `ChannelColourPalette` (grade 6x2 com 12 cores predefinidas, visto na cor atual, tooltip com o nome, fecha em escolha/clique fora/Esc e devolve o foco ao painel principal), duas setinhas vetoriais 22x13 logo abaixo do display (esquerda/direita) que chamam `MainComponent::moveChannel` para trocar o canal com o vizinho (seta apagada nas pontas 1/12); o layout usa o slot físico `index % 6` e há 12 instâncias de TrackStrip (6 visíveis por banco), nome/entrada mapeados por `trackNameBounds` do SVG/fundo, medidor de compressor no Analog_01; no Analog_01 usa os sprites novos `ch-rec/mute/solo-button` externos ou embutidos alinhados ao fundo atual, trilhos/botões/medidores próprios do export)
    MasterStrip.h/.cpp               overlay do master 3D (Light: HIGH/MID/LOW/COMP/SAT, 4 LEDs de GR, fader e 2 medidores L/R; Analog_01 atual: COMP/LOW/HIGH/SAT com medidor Bus Comp `BusCompMeter`, GAIN OUT ligado ao `fader`, monitorOut no knob grande `Knob-azul-grande`, medidor de saída estéreo `OutputMeter` na fenda `output meter`, display GR do limiter com `LimiterGrMeter` de cima para baixo, MID/fader/medidores L/R antigos ocultos quando o SVG indica o layout novo)
    ReverbPanel.h/.cpp               overlay do reverb 3D (LEVEL/TIME/PRE-DELAY/TONE)
    DeckPanel.h/.cpp                 ReelPanel (quadros Tape_XXXX.png do cache completo; PLAY/REC ~200°/s, REW/FFW segurados aceleram para 720°/s inclusive no PLAY e param no limite), VuPanel (agulha recortada pela caixa `UV-L`/`UV-R` e pivotada em `VU-center-L/R`), CounterPanel (dígitos), TransportButton 3D (REW/STOP/PLAY/PAUSE/FFW/REC em X/Y do export_ui, STOP 103 px)
    WaveformPanel.h/.cpp             visor full-width (1702x86): waveform em tinta escura no Light e marrom claro (`#c4a484`) no Analog_01, zoom horizontal pela roda do mouse e pan arrastando com o botão do meio (duplo clique restaura a visão completa), knob de zoom vertical (0,25x..4x, puramente visual) ao lado do GRID habilitado somente em Solo (valor persistido globalmente em `%APPDATA%\TR-256\waveform-zoom.txt` pelo MainComponent); com o [--] aceso o playback/playhead tambem ficam limitados a IN..OUT; com ele desligado o playhead pode ser posicionado antes do IN e a reproducao toca desde antes do IN atravessando IN/OUT, botão GRID que mostra o grid de compassos em tracinhos nas bordas superior/inferior com subdivisões de tempo menores entre eles e liga/desliga o snap junto (atalho `/` via `toggleGrid`; callback `onGridChanged(bool)` avisa o MainComponent para persistir `project.gridEnabled` no `.rec` schema 10; `setGridEnabled` programático é silencioso ao carregar), botão CENTER entre GRID e IN que liga/desliga a centralização do playhead com a waveform passando por ele desde o início do áudio (escolhe uma janela centrada de metade da linha do tempo limitada a 1..8 s quando a visão estava inteira, mantém o zoom atual se já zoomado, acompanha playback/gravação/seek, mantém o playhead no centro também em t=0/fim com margem vazia antes/depois do áudio, mantém o centro no zoom de roda, bloqueia o pan com botão do meio e restaura a janela padrão no duplo clique; estado só da sessão, sem persistência), botão `[--]` entre IN e OUT que dá zoom para encaixar o intervalo IN..OUT no display com zoom/pan limitados ao trecho (restaura a visão anterior ao desligar; preferência persistida em `%APPDATA%\TR-256\waveform-view.txt` pelo MainComponent; atalho `;` via `toggleTrimOnly` com a mesma validação de IN/OUT ativo), faixa de clipes no Solo em UMA linha por pista (sem empilhar takes/camadas e sem rotulos L1/L2; `visibleClipSegments` resolve os trechos efetivos pela camada mais alta e `clipRectForSpan` desenha/hit-testa esquerda|novo|direita; preview de arraste em retangulo proprio; arrastar corpo para mover, laterais para aparar, fatiar no playhead, duplicar, deletar; com Ctrl sobre o clipe mostra a linha horizontal de clip gain com alça e etiqueta dB e Ctrl+arraste vertical ajusta 0,5 dB/px ou 0,1 dB/px com Shift, com preview via `onClipGainChanging`/commit `onClipGainChanged` e tooltip da waveform suprimido durante o overlay; snap ao grid quando GRID ativo), marcadores e botões GRID/CENTER/IN/[--]/OUT/PUNCH IN/PUNCH OUT com cores por skin; botões IN/OUT são toggles acesos (contorno no mesmo tom da waveform, acompanhando `colors.json`) enquanto o marcador está ativo e um segundo clique apaga o marcador (o outro é preservado)
    Toolbar.h/.cpp                   barra de comandos sobreposta à top-bar do render (projeto, status, MIX A/B + BYP, METRÔNOMO + volume + LEDs de tempo + BPM, UNDO/REDO, MONITOR/LYRICS/PROJECT/EXPORT/HACK/SETTINGS): pílula de BPM (largura 128 px lógicos) preenchida em cinza claro com texto cinza escuro; botões de texto compactos MIX A/B (rótulo dinâmico MIX A ou MIX B mostrando o slot ativo; um clique alterna) e BYP (abreviação do bypass global, tooltip completo), à esquerda do MONITOR, e botões-ícone de 32 px com glifos vetoriais 18x18 no mesmo cinza escuro (metrônomo inclinado, fones de ouvido MONITOR, raio HACK, documento LYRICS, pasta PROJECT, caixa/seta EXPORT, engrenagem SETTINGS e setas curvas espelhadas UNDO/REDO), sem texto visível e com tooltips; o EXPORT mostra uma barra de progresso sob o ícone durante a exportação; todos os toggles (MONITOR, METRÔNOMO, MIX A/B, BYP e painéis PROJECT/LYRICS/HACK/EXPORT/SETTINGS) acesos usam preenchimento azul pouco saturado (#4f789b, hover #5b84a6, down #436987) com ícone/texto claro #f1f5f8 e contorno cinza escuro neutro #3f3f3f (sem azul no contorno); volume e pontos de batida neutros; textos diretos da barra em cinza muito claro no Analog_01 e em grafite no Light; ordem esquerda->direita: MIX A/B, BYP, MONITOR, METRONOME, knob de volume, LEDs, pílula BPM, UNDO, REDO, separador vertical discreto (`panelSeparatorX`, 1 px com ~22% de alfa em y=7..28) e o grupo de paineis HACK, LYRICS, PROJECT, EXPORT, SETTINGS (botao-ícone **HACK** abre/fecha o painel HACK via `onAmpToggled`/`setAmpPanelOpen`, aceso quando o painel esta aberto, exclusivo com os demais paineis)
    ProjectsPanel.h/.cpp             painel lateral direito real (441x1080, mesma arte Painel-lateral.png do skin ativo) da biblioteca de projetos com paleta neutra creme/cinza (sem azul): CURRENT PROJECT, caminho da pasta-base, CHANGE FOLDER/REFRESH, lista de projetos clicável (projeto aberto destacado em verde por barra/dot/nome, sem etiqueta OPEN), RENAME em botão-ícone de lápis (30x24, creme; diálogo com nome atual; renomeia pasta e `.rec` e atualiza o projeto aberto) e DELETE em botão-ícone de lixeira (30x24, coral; confirmação move a pasta para Backups; o projeto aberto abre o próximo), seção TEMPLATES (combo Empty Project + arquivos `.rectpl`, campo de nome + SAVE, DELETE habilitado só para template salvo e seleção usada pelo NEW PROJECT), campo de nome + NEW PROJECT (cria a partir do template selecionado ou do padrão 12 canais), status, X (mutuamente exclusivo com LyricsPanel; alterna sem redimensionar a janela)
    LyricsPanel.h/.cpp               painel lateral direito real (441x1080, arte Painel-lateral.png do skin ativo) com um único editor multilinha em creme (sem azul; seleção/foco creme quente) para letras e anotações, contagem de caracteres, X para fechar e salvamento automático no campo `lyrics` do `.rec`
    AmpPanel.h/.cpp                  painel lateral HACK / antigo AMP SIMULATOR (441x1080, arte Painel-lateral, abas compactas CH 1..12 em duas linhas de 6 (60x24 px, 5 px entre colunas: CH1..6 em y=84..108, CH7..12 em y=111..135), botao de insert HACK OFF/HACK ON de largura total 373x30 em x=34..407/y=148 acima do seletor de tipo (seletor de input IN1/IN2 removido do painel; a fonte fica no dropdown do canal; secao CABINET/BYPASS com CAB/BYPASS removida; cabinet sempre ativo junto com o amp; insert independente da fonte), linha CHANNEL/AMP em y=200, seletor de modelo CLEAN/CRUNCH/LEAD/BASS em y=222, afinador cromatico `AmpTunerDisplay` simetrico em x=34..407/y=258..386 (373x128, mesma largura dos racks/cabecote e demais controles; TUNER/IN no topo, nota grande centralizada no meio, status centralizado abaixo, medidor -50..+50 centralizado com margens iguais e agulha no centro), cabecote vetorial compacto em y=390..594 (altura 204, sem nome de modelo dentro do grille; grille y=488..580/altura 92) com a mesma largura dos racks (x=34..407, 373 px; grille x=52..389; face de knobs x=46..395, celulas de 58 px) e sem sombra embaixo, botao BYPASS 76x22 dentro do grille em x=300..376/y=546..568 (bypass somente do amp + cabinet; racks pos-amp continuam processando; coral quando ativo; status `AMP: BYPASS`), knobs GAIN/BASS/MID/TREBLE/PRESENCE/MASTER em y=409, sem textos de aviso abaixo do cabecote, sem titulo POST-AMP FX (texto removido), dois racks minimalistas comecando logo abaixo do amp: CHORUS azul (#5b8cff) em y=604..744 (altura 140) com 3 knobs de celula 68 px RATE/DEPTH/MIX e DELAY lilas (#c39bff) em y=756..896 (altura 140) com 4 knobs TIME/FDBK/TONE/MIX de 42 px (offset vertical do knob 50), cartoes tingidos com contorno/ponto/titulo na cor do rack e sem texto de rodape, cada rack com botao ON/OFF 58x22 no cabecalho e o DELAY com botao SYNC 58x22 ao lado do ON/OFF (knob TIME vira seletor de 8 divisoes com snap quando aceso, double-click volta a 1/8, texto no rodape `SYNC <div> - <ms> MS`); sem cartao de descricao do modelo; valores por canal no .rec e undo/redo)
    LookAndFeel.h/.cpp               cores dos widgets JUCE + popups/menus compactos no tema escuro (Rubik, cartão arredondado, cabeçalhos de seção com ponto, item selecionado com ponto azul, dica à direita)
    ExportPanel.h/.cpp                painel lateral EXPORT (441x1080, arte Painel-lateral): botoes MIX/STEMS, cartao de descricao do formato (STEMS - 12 RAW TRACKS), pasta de destino pre-configurada em <projeto>/mix ou <projeto>/stem, CHOOSE FOLDER (FileChooser nativo de diretorios) e USE DEFAULT, botao EXPORT MIX/EXPORT STEMS, barra de progresso e status; exclusivo com PROJECT/LYRICS/SETTINGS/AMP
    SettingsPanel.h/.cpp              painel lateral SETTINGS (441x1080, arte Painel-lateral, sem seletor de skin): AudioDeviceSelectorComponent (driver/dispositivo/canais/sample rate/buffer) e seletor/status/REFRESH de entrada MIDI (PIANO/S.PIANO/S.BASS/KICK/SNARE/HI-HAT/TOMS/CYMBAL); exclusivo com PROJECT/LYRICS/AMP
```

### Caminho de áudio em tempo real

```
controlador MIDI USB → juce::MidiInput → MidiMessageCollector
   → VirtualPiano (synth, 20 vozes) → synthBuffer (PIANO)
   → SampledInstrument piano (24 vozes) → sampledPianoBuffer (S.PIANO)
   → SampledInstrument baixo (12 vozes) → sampledBassBuffer (S.BASS)
   → SampledInstrument KICK (drums, 10 vozes) → kickBuffer (KICK)
   → SampledInstrument SNARE (drums, 10 vozes) → snareBuffer (SNARE)
   → SampledInstrument HI-HAT (hiHat, 12 vozes) → hiHatBuffer (HI-HAT)
   → SampledInstrument TOMS (drums, 10 vozes) → tomsBuffer (TOMS)
   → SampledInstrument CYMBAL (drums, 16 vozes) → cymbalBuffer (CYMBAL)
entradas do dispositivo (até 2)
   └─ pistas armadas: fonte IN1/IN2/IN1+2 ou PIANO/S.PIANO/S.BASS/KICK/SNARE/HI-HAT/TOMS/CYMBAL (buffer do instrumento); AMP (insert: IN1/IN2 cru + AmpSim)
                                          → captura crua na camada alvo (base só em pista vazia; nova camada em pista com conteúdo, punch ou overdub)
                                          → channel strip (trim → HP → EQ → comp → pan → fader → envio)
   -> insert AMP (inputSource 11): captura crua de IN1/IN2 na camada alvo (WAV seco); copia de monitoracao/playback passa por AmpSim (drive -> saturacao -> DC blocker -> tone stack -> cab -> master) antes do channel strip; o export aplica o mesmo AmpSim offline
   └─ demais pistas (tocando/gravando): resolve a camada mais alta cujo clipe cobre o playhead → channel strip
todas as pistas → soma no bus master + retorno do reverb (Freeverb com pré-delay e retorno)
→ EQ master → compressor master → saturação → GAIN OUT (fader master) → limiter −0,1 dBFS
→ fades de 5 ms (início de play/rec) → mistura do metrônomo e dos cliques (não gravados/exportados)
→ MONITOR OUT (atenuador só da saída ao vivo, 20 ms de rampa) → teto −0,1 dBFS → saída
```

- O callback faz `try-lock` de um `SpinLock` estrutural; operações da thread de
  mensagem que alteram buffers (carregar/limpar/reamostrar) são raras e, se
  colidirem, o callback simplesmente devolve silêncio naquele bloco.
- **Mexer em knobs/faders durante o playback não disputa esse lock:** os picos
  da waveform ficam em cache por pista (`computeTrackPeaks`, sem lock) e só
  são reescaneados quando o áudio muda (carregar, gravar, importar, limpar,
  mudar sample rate); girar um knob apenas recombina o cache (fader/mute/solo).
  O crescimento dos buffers de gravação também é pré-alocado fora do lock
  (`TrackAudio::allocateZeroedChunks`), e o callback só publica alguns
  ponteiros — evitando quedas de bloco (cliques/engasgos) durante o uso.
- Parâmetros são `std::atomic` (leitura de um snapshot por bloco); sem locks,
  alocações ou chamadas virtuais no caminho de tempo real.
- Medições (picos por pista/master, redução do compressor/limiter, pico de
  entrada) são atômicas e decaem exponencialmente por bloco para os medidores.

---

## Verificação realizada (runtime real, ASIO Universal Audio Volt 44,1 kHz / 512)

- Build **Release** com MSVC 14.52 / VS 2026 sem warnings no código do projeto.
- `--render-preview 1820 1080` comparado com o render 3D do Blender (layout,
  faceplate, knobs/ponteiros, faders, carretéis, VUs, contador, waveform,
  botões de transporte e marcadores).
- **Gravação**: pista 1 armada (`IN1`) + REC por ~3 s → `Pista 1.wav` 24-bit
  estéreo 44,1 kHz (884 736 bytes de dados, 3,344 s) e `.rec` com duração,
  parâmetros e nome em UTF-8 ("Violão"); estado GRAVANDO, rolos girando,
  botões PLAY/REC ativos, botões de arme desabilitados durante a gravação.
- **Playback** com tons sintéticos (440/660 Hz na Pista 1 com 4 s; 330 Hz na
  Pista 2 em 48 kHz com 2,5 s — reamostrada para 44,1 kHz): contador, playhead,
  waveform geral, LEDs das pistas 1/2, LEDs do master, VUs e LEDs de GR
  reagindo; PAUSE congela o contador e solta os medidores; PLAY após o fim
  reinicia do zero; parada automática no fim da linha do tempo.
- **Overdub**: pista 3 armada (`IN1`) gravando a partir de ~1,0 s com o
  transporte pausado → `Pista 3.wav` com 3,843 s (silêncio até o playhead +
  trecho gravado) e duração atualizada no `.rec`.
- **Finalizar com Espaço** durante gravação: `Pista 4.wav` salva (1,788 s) e
  transporte parado.
- **Export**: `Mix/Meu Projeto (mix).wav` 24-bit estéreo 44,1 kHz com 4,000 s;
  pico 0,766 / RMS 0,364 (mix processado com EQ/comp/saturação ativos e sem
  clipping), enquanto os crus têm pico 0,350 / 0,250.
- **Scrub**: segurar → leva o contador ao fim (02:50) e para no limite; clique
  na waveform move o playhead (20% → 00:00:47). **STOP** volta a 00:00:00.
- **Mute/Solo**: pista 2 muda com solo ativo em outra pista → saída silenciosa
  (medidores zerados); ao desmutar com solo ativo continua silenciosa; sem solo
  volta a tocar.
- **Knobs/faders**: arrasto do fader da pista 1 (0,7 → 0,879) e do PAN
  (0,5 → 0,649) refletidos no `.rec` após autosave.
- **Rename**: duplo clique → editor com contorno azul; digitar "guitarra" +
  Enter → "GUITARRA" no painel e no `.rec`.
- **Context menu**: botão direito no nome → "Importar WAV para esta pista…" /
  "Limpar pista"; confirmação moveu `Pista 2.wav` para `Backups/` e zerou a
  duração no `.rec`.
- **Cópias de segurança**: numa pasta de teste isolada (`--project-folder`),
  regravar a pista 1 criou `Backups/Pista 1 anterior <data>.wav` com o áudio
  original intacto (pico 0,300 / RMS 0,212) enquanto o novo `Pista 1.wav` ficou
  com o trecho regravado; corromper o `.rec` e reabrir restaurou-o
  automaticamente de `Backups/<projeto> (anterior).rec`; “Limpar pista” moveu o
  WAV para `Backups/Pista 1 limpa <data>.wav` em vez de excluí-lo.
- **Troca de projeto**: abrir outra pasta (via `last-project.txt`) carregou
  `Projeto B` com `Pista 2.wav` e waveform correspondente.
- **Painel de projetos (verificado ao vivo em pastas temporárias
  isoladas)**: biblioteca `tr256_library_test` com `Alpha` (WAV 2 s) e `Beta`
  (WAV 4 s); ao abrir `Alpha` com `--project-folder`, o botão **PROJECT** abriu
  a seção de projetos no painel lateral direito de 441 × 1080 px lógicos (arte
  `Painel-lateral.png`, botão aceso), alargando a janela de 1472 para 1838 px de
  cliente, com caminho da biblioteca,
  `CURRENT PROJECT = ALPHA`, `2 PROJECTS` e as linhas `Alpha` (destacada em
  verde com `OPEN`) e `Beta`. Clicar em `Beta` trocou na hora (barra superior
  `BETA` / `Project loaded: Beta`, painel `CURRENT PROJECT = BETA`, `Beta OPEN`,
  `Opened: Beta`, mantendo o painel aberto). Clicar em **NEW PROJECT** com o
  campo vazio criou `New Project/New Project.rec`, abriu-o como `NEW PROJECT`
  (`OPEN`, `Project created: New Project`) e atualizou a lista para 3 projetos;
  digitar `Song Two` e clicar **NEW PROJECT** criou `song two/song two.rec` e o
  abriu como `SONG TWO` (`4 PROJECTS`, campo limpo). Criar `Gamma/Pista 1.wav`
  fora do app e clicar **REFRESH** adicionou `Gamma` à lista (`5 PROJECTS`).
  **CHANGE FOLDER** abriu o seletor nativo de pastas; escolher
  `tr256_library_other` mostrou `1 PROJECT` (`Delta`), manteve `SONG TWO` como
  projeto atual (fora da biblioteca) e clicar em `Delta` carregou `DELTA`
  (`Project loaded: Delta`). O `X` e o botão **PROJECT** fecharam o painel e
  restauraram o palco 3D completo. Caminho, contagem, destaque, etiqueta `OPEN`,
  status do painel e estados dos botões foram conferidos por screenshot; a
  sessão de teste com `--project-folder` não gravou `projects-folder.txt` nem
  `last-project.txt`.
- **Renomear projeto (verificado ao vivo em biblioteca temporária isolada)**:
  com `Alpha` aberto e `Beta` na lista, o botão **RENAME** da linha de `Alpha`
  abriu o diálogo `Rename project` com `Alpha` selecionado; digitar `Song One`
  e confirmar renomeou a pasta `Alpha` → `Song One` e `Alpha.rec` →
  `Song One.rec` (WAV preservado), manteve `Song One` aberto e destacado como
  **OPEN**, atualizou a barra superior para `SONG ONE`, gravou `name` =
  `Song One` no `.rec` e o status `Project renamed: Alpha -> Song One`. Em
  seguida, **RENAME** em `Beta` (não aberto) com `Song Two` renomeou pasta e
  `.rec` sem trocar o projeto aberto; reabrir `Song Two` com `--project-folder`
  mostrou `SONG TWO` na barra superior. Tentar confirmar sem mudar o nome
  mostrou `Project name unchanged` sem alterar arquivos; o diálogo também foi
  conferido com o texto selecionado e botões `Rename`/`Cancel`.
- **Configurações de áudio**: janela abre com seletor INTERFACE SKIN, ASIO/Universal Audio Volt,
  canais, sample rate, buffer, Test, Control Panel e Reset Device; fechar volta
  o foco à janela principal. `audio-device.xml`, `last-project.txt` e
  `projects-folder.txt` são gravados em `%APPDATA%\TR-256`.
- **Atalhos**: Espaço (play/pause e finalizar gravação), R (gravar) e ←/→
  (scrub) testados com teclado real simulado.
- **Metrônomo — autoteste offline** (`--metronome-selftest`, 48 kHz, blocos de
  512): 120 BPM a 100% → 5 cliques em 0 / 0,5 / 1,0 / 1,5 / 2,0 s, com acento
  nos tempos 0 e 4 (pico 0,3684 contra 0,2498); a 50% → picos pela metade
  (0,1842 / 0,1249); a 0% → nenhum clique; 60 BPM a partir de 0,75 s → 2
  cliques em 1,0 e 2,0 s; 180 BPM → 6 cliques a cada 0,3333 s; 300 BPM → 5
  cliques a cada 0,2 s; desligado ou com transporte parado → nenhum clique;
  todos os inícios a ≤ 6 amostras da grade (atraso de detecção do limiar).
- **Metrônomo — interface e persistência**: botão METRÔNOMO acende em verde e
  os LEDs de tempo piscam durante o PLAY (o 4º tempo apareceu verde no
  instante esperado); “− 120 BPM +” aceitou cliques (+5), arrasto (+10) e
  cliques (−2) → 133 BPM salvo no `.rec`; duplo clique voltou a 120 BPM;
  mini knob de volume arrastado de 80% para ~50% (0,502 salvo em
  `metronome.volume`, com “Volume do metronomo: 50%” na barra de status);
  após fechar e reabrir, o botão voltou aceso e o BPM restaurado do `.rec`.
- **Skin 3D (verificado ao vivo em pasta temporária isolada)**: drag no knob
  INPUT da pista 1 (0,5 → 0,677), drag no fader (→ 0,676) e botão de arme
  refletidos no `.rec` e nos overlays; PLAY, PAUSE e STOP funcionaram (contador,
  status e botões com as imagens 3D); clique na waveform moveu o playhead para
  ~1,99 s; botões IN/OUT/PUNCH na tela full-width marcaram 0,999 s / 2,000 s no
  `.rec`. O faceplate vem de `export_ui-def/background_completo.png` (render 3D do
  Blender, 1820×1080) embutido inteiro em `assets/ui3d/faceplate.png` (sem
  recorte) e os overlays são posicionados pelo mapeamento novo
  (`areas_clique.svg`, `coordenadas_imagens.txt` e medição dos pixels do
  fundo); a barra de comandos fica dentro da `top-bar` renderizada, o master
  não tem knob GAIN e os carretéis usam os 139 quadros `Tape_XXXX.png`.
- **Fader pelo `areas_clique.svg` (verificado ao vivo em pasta temporária
  isolada)**: com `fader-path-ch1..6` e `fader-path-master` no SVG externo do
  Analog_01 (`Y = 726,63..887,72`, centro X `121,54` no canal 1), o cap da
  pista 1 foi levado ao topo e à base por clique no fader; os centros medidos
  na captura ficaram em ~726,6 px (topo) e ~887,7 px (base), e os sprites do
  cap ficaram inteiros dentro da janela sem corte (componente expandido para a
  altura do cap em volta dos limites do path). O `--render-preview` do
  Analog_01 (valor 0,7 → centro Y ≈ 775 px) e o do Light (curso fixo
  698..916 px) foram conferidos; F5/skin switch/restart relê o SVG.
- **Botão `[--]` (zoom IN/OUT na waveform, verificado ao vivo em pasta
  temporária isolada)**: projeto com `Pista 1.wav` de 8 s e `trimStart = 2,0`,
  `trimEnd = 6,0` no `.rec` mostrou os marcadores IN (25%) e OUT (75%) e, com o
  botão `[--]` (entre IN e OUT, desabilitado sem IN/OUT) desligado, a waveform
  completa com os marcadores IN/OUT e as áreas externas escurecidas. Um clique
  no símbolo o acendeu e aplicou zoom enquadrando exatamente 2..6 s em toda a
  largura do visor (waveform, grid, clipes, punch e playhead nessa escala), com
  os **marcadores IN/OUT omitidos** (sem linhas, bandeirinhas ou rótulos);
  a roda do mouse continuou dando zoom dentro desse trecho (com o zoom
  limitado a IN..OUT) e um segundo clique restaurou a visão completa anterior,
  os marcadores e o escurecimento externo. O layout `IN [--] OUT` foi
  conferido nos dois skins e o `--render-preview` mostra o símbolo entre IN e OUT.
- **Persistência do `[--]` (verificado ao vivo em pasta temporária
  isolada)**: com o projeto de trim `2..6 s`, clicar no `[--]` gravou
  `on` em `%APPDATA%\TR-256\waveform-view.txt`; fechar e reabrir o programa com
  o mesmo projeto restaurou o botão já aceso, a waveform enquadrada em 2..6 s
  sem os marcadores IN/OUT; um novo clique gravou `off` e mostrou a visão
  completa com marcadores (preferência restaurada como `off` ao final do
  teste).
- **Medidor Bus Comp do master (verificado ao vivo em pasta temporária
  isolada)**: com `bus-comp-screen`/`bus-comp-center` no SVG externo e o novo
  fundo, a agulha aparece apenas dentro da tela azul (recortada pelo
  componente) e descansa apontando para o tick **0**. Num projeto temporário
  com `Pista 1.wav` estéreo de 8 s (seno 220 Hz, pico 0,9), arrastar o knob
  **COMP** do master para baixar bem o limiar e tocar fez a agulha deslocar até
  o lado direito (20 dB, batente), acompanhando
  `engine.getMasterReductionDb()`; ao parar/ficar sem redução ela volta ao 0.
  Também foram conferidos no preview/live: o antigo knob **MID** do master não
  aparece mais (fica oculto porque o novo SVG não tem
  `knob-eq-mid-master`) e os quatro pontos de GR do master são ocultados no
  Analog_01 (não cobrem mais o rótulo SAT); no Light os quatro pontos
  continuam. Os knobs COMP/LOW/HIGH/SAT, os quatro knobs do reverb, o fader
  master (limites atualizados `Y = 726,63..895,29`) e os medidores L/R seguem
  os paths do `areas_clique.svg`.
- **VUs recortados + cores dos knobs do master (verificado por
  `--render-preview` e ao vivo)**: `UV-L`/`UV-R` do SVG atual do Analog_01
  limitam a área das agulhas a `x≈1148,8..1436,1` / `1468,5..1755,8`,
  `y≈476,3..629,7`; os pivôs continuam em `VU-center-L/R` (`y≈648,3`, abaixo
  da tela), então a haste inferior da agulha é cortada na borda da tela como
  no Bus Comp, sem vazar para a carcaça. O `bus-comp-screen` ajustado
  (`y≈305,4..384,2`) foi relido pelo mesmo parser. Cores padrão conferidas no
  preview: **COMP do master = azul** (`Knob-azul`) e **SAT do master =
  vermelho** (`Knob-vermelho`), com `Knob-preto` nos demais; o `--render-preview`
  do Light também foi regerado (mantém as janelas completas de VU e os quatro
  pontos de GR do master).
- **IN/OUT + Punch-in — status e fluxo**: com uma pista de 4 s, IN e OUT
  marcaram ~0,966 s e ~1,964 s no `.rec`; o PLAY a partir do OUT voltou ao IN,
  tocou dentro do intervalo e parou sozinho no OUT; a exportação gerou um WAV
  de ~0,999 s (só o intervalo IN..OUT). Com punch-in em 2,0 s e punch-out em
  5,0 s numa pista de 10 s (REC a partir de ~0,5 s), o status passou por
  `Punch pre-roll...`, `Recording`, `Punch-out - Playing` e `Track saved`: a
  captura terminou sozinha em 5,0 s, o transporte continuou tocando e o WAV
  base de 10,0 s permaneceu com o hash original (a take nova foi para
  `Pista 1 camada 1.wav`).
- **Punch em camadas (não destrutivo) — verificado ao vivo em pastas temporárias
  isoladas** (ASIO Universal Audio Volt 44,1 kHz / 512):
  - *Camada de cima silenciosa (`PIANO` sem tocar)*: pista 1 com seno de 440 Hz
    / 10 s (pico 0,35), punch-in em 2,0 s e punch-out em 5,0 s. O `.rec` (schema
    2) salvou `layers: [{"index":1,"file":"Pista 1 camada 1.wav","offsetSeconds":2.000...}]`
    e clipes `layer 0 [0..10]` (base) e `layer 1 [2.000..5.0]` (punch, linha
    `L2` no Solo); o hash de
    `Pista 1.wav` base ficou **idêntico** ao original e `Pista 1 camada 1.wav`
    (3,000 s, 24-bit) foi criado à parte. A exportação mostrou o seno fora do
    punch (440 Hz ~0,643; pico ~0,70/RMS ~0,455) e **silêncio** em 2,05..4,95 s
    (440 Hz ~0,0011; só resíduo de reverb/compressor do master) — a camada de
    cima substitui a de baixo, sem soma. Em SOLO, o visor mostrou duas linhas:
    `GUITAR L2` em cima (clipe do punch `[2..5]`) e `GUITAR L1` embaixo (base
    `[0..10]`).
  - *Encolher a camada de cima*: arrastar a borda direita do clipe `L2` de
    5,0 s até ~4,0 s salvou `layer 1` com `[2.000..3.998]` e `full 2..5`;
    nova exportação manteve 2,05..3,90 s em silêncio (440 Hz ~0,0018) e
    **revelou o seno da base em 4,10..4,90 s** (440 Hz ~0,644; pico ~0,637/RMS
    ~0,456).
  - *Deletar a camada de cima*: selecionar o clipe da camada superior e
    pressionar Delete removeu-o do `.rec` (ficou só `layer 0 [0..10]`;
    `Pista 1 camada 1.wav` continuou no projeto e o WAV base seguiu intacto). A
    exportação seguinte voltou a ter o seno em 2,05..4,95 s (pico ~0,620/RMS
    ~0,456, igual a 5,05..9,9 s) — a camada de baixo reapareceu.
  - *Take com piano (notas C4/E4/G4 injetadas temporariamente pelo callback
    MIDI)*: sobre seno de 440 Hz / 10 s (pico 0,10), o punch em 2..5 s gerou
    `Pista 1 camada 1.wav` (3,000 s) só com o piano (pico 0,5185 / RMS 0,1111;
    componente de 440 Hz ~0,0004, ou seja, sem o seno da base) e manteve o hash
    de `Pista 1.wav` original. A exportação ficou com o seno fora do punch
    (440 Hz ~0,295) e, em 2,05..4,95 s, só o piano (pico ~0,912/RMS ~0,225;
    440 Hz ~0,0016 — base oculta, sem soma). Após fechar e reabrir o projeto, a
    camada foi recarregada do `.rec`/WAV e uma nova exportação produziu os
    mesmos valores (pico ~0,912/RMS ~0,225; 440 Hz ~0,0016 no punch). O injetor
    temporário de MIDI foi removido antes do commit e o build final foi
    recompilado e testado (autoteste, preview e testes ao vivo).
- **Clipes + Solo (verificado em pasta temporária isolada)**: no modo Solo os
  clipes aparecem como retângulos arredondados nas linhas por camada
  (`L2`/`L1`); o arraste de laterais e o Delete/Backspace funcionaram como
  descrito acima sem alterar os WAVs; o botão direito sobre um clipe abriu o
  menu com a opção `Delete clip`.
- **Volume dos cliques do transporte**: ganho de 0,5× (−6 dB) aplicado na
  mistura após o limiter (pico original de `click-press.wav` 0,621 → ~0,31;
  `click-release.wav` 0,261 → ~0,13), sem afetar gravação, medidores ou export.
- **Piano virtual — autoteste offline** (`--piano-selftest`, 48 kHz, blocos de
  256): nota C4 vel. 0,8 → pico 0,1841, silêncio antes da nota, release zerado
  após 0,85 s, canais L/R idênticos e valores finitos; sustain CC64 manteve o
  pico 0,1069 em 0,60..0,80 s após o Note Off e zerou após soltar o pedal;
  velocity 0,25 → pico 0,0408 contra 0,2306 em velocity 0,95; acorde de 6 notas
  somou vozes (pico 0,8623 vs. 0,1841 de uma nota) e liberou as vozes; 26 notas
  simultâneas (mais que as 20 vozes) permaneceram finitas (pico 0,9545) e o
  All Notes Off (CC123) zerou a cauda. Resultado `OVERALL: OK`.
- **Piano virtual — ao vivo em pasta temporária isolada** (ASIO Universal Audio
  Volt 44,1 kHz / 512, notas MIDI injetadas pelo callback de entrada): o badge
  da pista 1 ciclou (na época, o clique no badge ciclava as fontes; hoje ele
  abre o menu dropdown) `IN1 → IN2 → IN1+2 → PIANO`; a janela **SETTINGS** listou
  `Off`, `Volt 2` e `Q Mini`, abriu `Volt 2` (status `MIDI: Volt 2`, ponto de
  atividade), trocou para `Off` (`MIDI: off`, medidores zerados) e voltou para
  `Volt 2`; a escolha ficou salva no `audio-device.xml`. Com a pista 1 vazia
  armada em `PIANO`, o LED da pista acendeu com as notas ao vivo (monitoração
  sem gravação prévia). Um REC de ~4,33 s gerou `Pista 1.wav` 24-bit estéreo
  44,1 kHz com 190 976 quadros, pico 0,5185 / RMS 0,1056, sem clipping e com
  os pulsos dos acordes visíveis na waveform; o `.rec` salvou `inputSource: 3`
  e o clipe `[0..4.331]`. Ao reabrir o projeto, o badge voltou em `PIANO`, a
  waveform e o projeto foram restaurados. O injetor temporário de MIDI foi
  removido antes do commit e o build final foi recompilado e testado com o
  autoteste e o preview.
- **Instrumentos sampleados — autoteste offline** (`--sampled-selftest`, 48 kHz,
  blocos de 256): pack do Salamander decodificado (180 amostras/180 zonas) e
  pack do baixo (12/12); piano C4 vel. 0,8 → pico 0,1966, silêncio antes da
  nota, release zerado após 1,05 s, canais L/R idênticos e valores finitos;
  velocity 0,25 → pico 0,0336 contra 0,2633 em velocity 0,95; sustain CC64
  manteve pico 0,0562 em 0,55..0,85 s após o Note Off e zerou após soltar o
  pedal; baixo E1 (MIDI 28) → pico 0,3536 com cauda zerada após o release e
  fallback transposto C4 → pico 0,3534. Resultado `OVERALL: OK` (processo
  completo de decodificação + render em ~1,2 s).
- **Instrumentos sampleados — ao vivo em pasta temporária isolada** (ASIO
  Universal Audio Volt 44,1 kHz / 512, notas MIDI injetadas temporariamente
  pelo callback de entrada): pista 1 com 4 cliques no badge (na época, o clique
  ciclava as fontes; hoje o badge abre o menu dropdown) (`IN1 → IN2 →
  IN1+2 → PIANO → S.PIANO`) ficou `S.PIANO`; armada e vazia, o LED da pista e
  os VUs acenderam monitorando o Salamander ao vivo; um REC de ~3,67 s gerou
  `Pista 1.wav` 24-bit estéreo 44,1 kHz com pico 0,3292 / RMS 0,0600 e o
  `.rec` salvou `inputSource: 4`. A pista 2 ciclou de `IN2` até `S.BASS`
  (`inputSource: 5`), monitorou o baixo sampleado com LED/VU ativos e gravou
  `Pista 2.wav` de ~3,68 s com pico 0,8917 / RMS 0,1006 (acorde de 3 notas
  sobrepostas) no teste anterior. Os rótulos `S.PIANO` e `S.BASS` cabem no
  badge sem cortar os nomes das pistas; ao reabrir o projeto, os badges e as
  waveforms são restaurados. O injetor temporário de MIDI foi removido antes
  do commit e o build final foi recompilado e testado com os autotestes e o
  preview; nenhum sample original em `Samples/` foi alterado.
- **Menu dropdown de fontes — ao vivo em pasta temporária isolada** (ASIO
  Universal Audio Volt 44,1 kHz / 512): o badge da pista 1 passou a exibir a
  seta (`IN1 ▾`); um clique abriu o menu compacto com **INPUTS** (`IN1`, `IN2`,
  `IN1+2`) e **INSTRUMENTS** (`PIANO` com dica `synth`, `S.PIANO` e `S.BASS`
  com dica `sampled`), cartão escuro arredondado, item atual marcado com ponto
  azul e o badge ativo com a seta invertida. Seleção por mouse (`S.PIANO`,
  `S.BASS`) e por teclado (`↓` ×4 + Enter → `PIANO`) atualizou o badge e o
  `.rec` (`inputSource: 4`, `5` e `3`); `Esc` cancelou sem alterar a fonte.
  Ao reabrir o projeto, os badges `S.PIANO`/`PIANO` e o ponto azul no item
  selecionado foram restaurados. Os rótulos `IN1`/`IN2`/`PIANO`/`S.PIANO`/
  `S.BASS` e os nomes das pistas (`1 Guitar`, `2 Vocals`, etc.) continuam
  cabendo na janela do canal sem corte; o menu também usa o mesmo visual
  compacto nos demais popups do app. `--render-preview`, `--piano-selftest` e
  `--sampled-selftest` (`OVERALL: OK`) foram reexecutados no build final. O
  menu dropdown recebeu depois o grupo **DRUMS** (`KICK`, `SNARE`, `HI-HAT`,
  `TOMS`, `CYMBAL`), testado na seção de bateria abaixo.
- **Bateria GM — autoteste offline** (`--drums-selftest`, 48 kHz, blocos de
  256): os 5 packs decodificaram com os totais esperados — KICK 32 amostras/118
  zonas, SNARE 29/163, HI-HAT 32/177, TOMS 55/280, CYMBAL 64/154. Varredura das
  notas 35..59 no canal 10: todas as notas mapeadas soaram (pico mínimo 0,770
  no KICK 35/36; 0,638 no SNARE 37/38/40; 0,277 no HI-HAT 42/44/46; 0,486 nos
  TOMS 41/43/45/47/48/50; 0,312 no CYMBAL 49/51/52/53/55/57/59) e todas as não
  mapeadas ficaram em silêncio (pico 0,000000), inclusive a nota 60; o kick 36
  também soou no canal 1. One-shot: com Note Off aos 0,04 s ainda havia cauda em
  0,10..0,40 s (kick 0,1533; snare 0,0725; hi-hat aberto 0,4676; tom 0,2672;
  crash 0,5681). Velocidade: kick 0,25 → 0,4509 contra 0,8784 em 0,95; snare
  0,2360 contra 0,7263. Round-robin: 8 hits iguais no kick 36 produziram 4
  picos distintos. Choke: 1 voz aberta ativa antes do fechado e 1 depois (a
  aberta some em ~25 ms) para 42 e para 44, inclusive com duas abertas
  sobrepostas (2 → 1). Padrão de bateria completa nos cinco instrumentos ao
  mesmo tempo: KICK 0,889, SNARE 0,890, HI-HAT 0,454, TOMS 0,705, CYMBAL 0,852,
  L/R idênticos e valores finitos. Resultado `OVERALL: OK` (~0,8 s).
- **Bateria GM — ao vivo em pasta temporária isolada** (ASIO Universal Audio
  Volt 44,1 kHz / 512, padrão MIDI temporariamente injetado no motor e removido
  antes do commit): o menu dropdown mostrou o grupo **DRUMS** com as dicas
  `35/36`, `37/38/40`, `42/44/46`, `41-50` e `49-59`; por teclado no dropdown
  as pistas 1–5 receberam `KICK`, `SNARE`, `HI-HAT`, `TOMS` e `CYMBAL` (badges
  e nomes das pistas sem corte, inclusive `CYMBAL`) e o `.rec` salvou
  `inputSource` 6, 7, 8, 9 e 10. Com as cinco pistas armadas e **MONITOR**
  ligado, LEDs/VUs reagiram às notas GM (canal 10: 35/36, 37/38/40, 42/44/46,
  41/43/45/47/48/50, 49/51/52/53/55/57/59, em dois ciclos de 2,4 s) e um REC de
  ~6,01 s gerou cinco WAVs 24-bit estéreo 44,1 kHz de 6,014 s sem clipping:
  `Pista 1.wav` (kick) pico 0,8726 / RMS −22,4 dBFS; `Pista 2.wav` (snare)
  0,7803 / −25,4; `Pista 3.wav` (hi-hat) 0,4921 / −26,2; `Pista 4.wav` (toms)
  0,7194 / −19,8; `Pista 5.wav` (cymbals) 0,7925 / −20,4. O `.rec` registrou
  os 5 clipes de 6,014 s, `inputSource` `6,7,8,9,10,1` e a pista 6 (IN2) não
  armada ficou sem WAV/clipe. O injetor temporário foi removido, o build final
  foi recompilado sem warnings e `--drums-selftest`, `--sampled-selftest`,
  `--piano-selftest` e `--render-preview` passaram (`OVERALL: OK`).
- **Edição de clipes (mover, fatiar, duplicar, snap) — autoteste offline**
  (`--clips-selftest`): grid de 120 BPM = 2 s e `snapToGrid` (1,10→2 s,
  2,90→2 s, 3,20→4 s); mover 1..3 s para 5..7 s manteve `sourceStart=1` e
  deslocou `full` para 4,5..8; aparar a esquerda para 2,5 s ajustou
  `sourceStart=2,5` mantendo o mesmo áudio no ponto; fatiar 0..8 s em 3 s gerou
  [0..3] + [3..8] com `sourceStart` 3 no lado direito e rejeitou corte na borda;
  duplicar 0..3 s com grid 2 s colocou a cópia em 4..7 s (origem 0..3), o
  segundo Ctrl+D foi para 8..11 s, compasso ocupado foi pulado para 8 s, sem
  snap a cópia ficou colada (2 s) e um clipe fora do grid (0,5..3,5) foi
  duplicado na linha 4 s; mover/aparar foram limitados pelos vizinhos da mesma
  camada (mover até 2 s antes do próximo, aparar até 4 s e depois até 2 s).
  Resultado `OVERALL: OK`.
- **Edição de clipes — ao vivo em pasta temporária isolada** (ASIO Universal
  Audio Volt 44,1 kHz / 512, projeto de teste com `Pista 1.wav` de 8 s contendo
  440 Hz em 0..2 s, 880 Hz em 2..4 s, 1320 Hz em 4..6 s e 1760 Hz em 6..8 s,
  clipe base [0..4], BPM 120 → compasso 2 s, pista em Solo): o menu de contexto
  do clipe mostrou `Slice at playhead (S)`, `Duplicate clip (Ctrl+D)` e
  `Delete clip`; os botões **GRID**/IN/OUT/PUNCH IN/PUNCH OUT estavam
  presentes (o antigo botão SNAP foi removido depois: o snap agora liga e
  desliga junto com o GRID). Um clique em 1,9 s selecionou o clipe e
  posicionou o playhead; **S** fatiou em 2,0 s (snap) gerando `[0..2 src0
  full0..4]` + `[2..4 src2 full0..4]`. **Ctrl+D** duplicou o pedaço
  selecionado no próximo espaço livre em 4,0 s (`[4..6 src0 full4..8]`).
  Arrastar o corpo dessa cópia de 5,0 s até o ponteiro em 6,2 s (início bruto
  5,2 s) encaixou no compasso 6,0 s, resultando em `[6..8 src0 full6..10]`;
  outro **Ctrl+D** criou `[8..10 src0 full8..12]` e estendeu a linha do tempo
  para 10 s (além dos 8 s do WAV original). O `.rec` foi salvo com schema 3 e
  os campos `sourceStart`, `fullStart/fullEnd` acima. A exportação
  `Mix/tr256_clips_live (mix).wav` (24-bit estéreo 44,1 kHz, 441 000 quadros =
  10,000 s) confirmou o mapeamento de origem: 0,5..1,5 s → 440 Hz (RMS
  0,2207), 2,5..3,5 s → 880 Hz, **4,5..5,5 s em silêncio total** (RMS 0,00000,
  sem vazar o 1320 Hz cru), 6,5..7,5 s → 440 Hz (a cópia moveu o áudio 440 Hz,
  não o 1760 Hz da camada) e 8,5..9,5 s → 440 Hz (duplicata além do WAV). Nenhum
  WAV de camada foi alterado. O build final foi recompilado sem warnings e
  `--clips-selftest`, `--drums-selftest`, `--sampled-selftest`,
  `--piano-selftest` e `--render-preview` passaram (`OVERALL: OK`).
- **Undo/redo de takes (REC/overdub/punch) - ao vivo em pastas temporárias
  isoladas** (Light, 44,1 kHz): numa pista vazia, uma take de ~1,20 s gravou o
  `Pista N.wav` na camada base (`layer 0`), o undo removeu o WAV/clipe
  (`dur=0`, `clips=[]`, WAV copiado para `Backups/`) e o redo o recriou. Sobre
  uma base de 4 s, o REC normal sem punch virou nova camada sem tocar na base:
  o undo removeu a camada/clipe e o redo restaurou, mantendo o hash do WAV
  base; um segundo REC e punches em camadas também preservaram as camadas
  anteriores, e cadeias de undo/redo restauraram base, camadas 1/2/3, `layers`
  e clipes sem inconsistência no `.rec`/WAVs; reabrir o projeto depois do undo
  manteve o estado restaurado.

- **Novos botões Rec/Mute/Solo do Analog_01 - preview e ao vivo**: o preview
  renderizado (`--render-preview ... --skin analog_01`) com a skin externa
  atualizada e com uma cópia do `TR-256.exe` sem `skins/` (fallback embutido)
  mostrou os sprites quadrados 33×33/34 alinhados aos botões gravados no
  fundo novo; no app ao vivo, clicar em Rec/Mute/Solo da pista 1 alternou os
  estados inactive→active corretamente, sem afetar os botões de transporte
  nem o skin Light. Build sem warnings.
- **Crossfade do punch em camadas - export verificado**: projeto sintético
  com base 440 Hz (4 s) e camada de punch 880 Hz (clipe 1..3 s) exportado pelo
  app (Light, 44,1 kHz): a varredura de 5 ms mostrou a camada base estável
  (~0,52) até 1,000 s, a transição cruzada em ~10 ms (0,467/0,121 em 1,000 s →
  0,130/0,401 em 1,005 s → 0,024/0,502 em 1,010 s) e a volta 880→440 em
  ~2,990..3,000 s, sem corte seco; o WAV cru da camada não é alterado.
- **REC normal/overdub totalmente não destrutivo - ao vivo em pasta temporária
  isolada** (Light, 44,1 kHz): pista 1 com base de 4 s (`Pista 1.wav`,
  1.058.444 bytes, SHA-1 `8e20b234a8...`) recebeu um REC normal **sem punch** de
  ~1,09 s a partir de ~0,999 s: o WAV base ficou com tamanho e hash idênticos
  (nenhum backup da base), nasceu `Pista 1 camada 1.wav` (288.872 bytes, offset
  0,9986 s) e o `.rec` manteve o clipe base `[0..4]` intacto + clipe
  `layer 1 [0,9986..2,0899]`; um segundo REC em ~2,5 s criou `Pista 1 camada
  2.wav` sem alterar base/camada 1, e um punch posterior criou a camada 3. O
  undo removeu a camada 3 (e, no teste inicial, a camada 1) sem regravar a
  base; o redo restaurou; numa pista vazia o REC normal gravou
  `Pista 2.wav`/clipe `layer 0` e o undo removeu o WAV (backup em `Backups/`);
  punch cancelado no pré-roll não deixou camada órfã; reabrir o projeto
  manteve exatamente as camadas/clipes/hashes.
- **Waveform ao vivo sem modo rolante (REC/overdub/punch) - ao vivo em pastas
  temporárias isoladas** (Light, 44,1 kHz): projeto com base de 4 s (envelope
  constante) e punch-in em 1,0 s / punch-out em 3,0 s: durante o pré-roll a
  waveform ficou idêntica à visão geral (só o playhead andou); na captura o
  trecho 1,0..captura atual foi redesenhado ao vivo mantendo a visão geral
  intacta antes do punch-in e depois do fim da captura; no punch-out a visão
  geral atualizou 1..3 s (camada nova) e o `Pista 1.wav` base manteve SHA-1
  `8e20b234a8...` (o WAV cru da camada ficou com 2,000 s). Com zoom (roda) e
  pan (arrasto do botão do meio) antes de um punch, a mesma janela
  ampliada/deslocada permaneceu no pré-roll, captura e punch-out, com o overlay
  ao vivo restrito ao intervalo gravado; num teste com **SOLO** ativo as faixas
  de clipes (`L1`/`L2`) continuaram visíveis durante pré-roll/captura. Em REC
  normal sobre pista com conteúdo a visão geral manteve 0..1 s e retomou o
  áudio base após o fim da take (camada nova silenciosa sem entrada), inclusive
  com zoom/pan ativos; em linha do tempo vazia (duração 0) o REC gravou
  `Pista 1.wav`/clipe `layer 0` de ~2,07 s e a visão acompanhou o crescimento
  durante a captura. Cancelar com R durante o pré-roll não criou WAV, camada
  nem clipe e a waveform ficou inalterada. `--clips-selftest` passou
  (`OVERALL: OK`).
- **Knob de zoom vertical da waveform (Solo) - Light e Analog_01 ao vivo**:
  projeto temporário com base de 4 s (envelope constante de 0,3; barra de 28 px
  no Light): sem Solo o knob ficou escurecido/desabilitado e clicar nele não
  moveu o playhead nem alterou a waveform; com **SOLO** ativo o knob habilitou,
  e arrastar +30 px (valor 0,5 → 0,75, ~2×) dobrou a altura do envelope para
  56 px, a roda do mouse (−2 passos → ~0,76×) reduziu para 22 px e o duplo
  clique voltou aos 28 px (1×); arrastar até o máximo (4×) preencheu todo o
  visor (clipped em ~86 px sem vazar para o painel). Desligar o SOLO
  desabilitou o knob e devolveu a waveform a 28 px; religar o SOLO reabilitou
  o knob com o valor mantido (~0,75 → 56 px). No **Analog_01** o dial escuro com ponteiro
  em marrom claro (`#c4a484`) ficou legível sobre o display e também dobrou o
  envelope de marrom claro; o hash do `.rec` permaneceu idêntico após o arraste
  (o knob é só visual e não entra no autosave/undo/redo).
- **Persistência do zoom vertical da waveform - Light e Analog_01 ao vivo**:
  em projeto temporário, com SOLO ativo, arrastar o knob +30 px gravou
  `%APPDATA%\TR-256\waveform-zoom.txt` com `0.747283` e deixou a waveform em
  ~2× (56 px); desligar o SOLO devolveu a waveform a 28 px e religar reaplicou
  56 px sem novo arraste. Fechar e reabrir o app (inclusive num projeto novo)
  manteve o knob desabilitado/escuro em 0,747 no modo normal e, ao ativar SOLO,
  aplicou a waveform em 56 px sem tocar no knob; duplo clique regravou
  `0.500000` e voltou a 28 px. No Analog_01, arrastar para 0,747 e reabrir o
  app restaurou o envelope de marrom claro ampliado (~2×) com o dial no valor
  salvo; o arquivo de preferência de teste foi removido ao final e os demais
  arquivos de `%APPDATA%\TR-256` não foram alterados manualmente.
- **REW/FFW limitado aos limites do `[--]`/IN-OUT - ao vivo em projetos
  temporários (Light, 44,1 kHz)**: projeto com base de 4 s e trim IN=1,0 s /
  OUT=3,0 s; com `[--]` aceso, segurar **FFW** (seta direita) por ~0,9 s parou o
  playhead no OUT (`00:03:00`, coluna na borda direita do view 1..3 s) e segurar
  **REW** (seta esquerda) por ~0,9 s parou no IN (`00:01:00`, borda esquerda);
  com o `[--]` desligado, REW a partir do IN não recuou além de 1,0 s e FFW
  parou em 3,0 s. Num projeto sem trim, FFW/REW continuaram percorrendo os
  limites da linha do tempo (4,0 s e 0 s).
- **Atalho C para o metrônomo - ao vivo em projeto temporário**: com o
  metrônomo desligado no `.rec`, pressionar **C** ligou (status
  `Metronome on (plays in PLAY/REC)`, `metronome.enabled=true` salvo no
  autosave) e pressionar **C** de novo desligou (`Metronome off`,
  `metronome.enabled=false`); segurar C e soltar antes de pressionar de novo
  alternou apenas uma vez por toque. O tratamento ignora atalhos enquanto um
  editor de texto está em foco.
- **Arquivo de cores do skin (`colors.json`) - ao vivo**: nas pastas externas
  `skins/light` e `skins/Analog_01` foram criados os `colors.json` padrão. No
  Light, trocar `light.waveformInk` para `#ff00ff` e `colours.green` para
  `#ffff00` e pressionar **F5** deixou a waveform magenta e os botões/markers
  ativos (ex.: PUNCH IN) amarelos na hora, sem reiniciar; um `colors.json`
  parcial só com `{"light":{"waveformInk":"#00aaff"}}` deixou a waveform azul e
  resetou as demais cores/accent para os padrões; restaurar o arquivo padrão e
  pressionar F5 voltou à waveform em tinta escura. No Analog_01, mudar
  `dark.waveformInk` para `#00ffaa` e `dark.displayGreen` para `#ff8800` + F5
  deixou a waveform verde-água e os nomes/badges das pistas laranja; um JSON
  inválido (`{ invalid json`) caiu nos padrões sem crash; restaurar o arquivo e
  F5 voltou ao marrom claro/padrões. Os demais arquivos dos skins e o `.rec`
  não foram alterados pelos testes.
- **Painel INFO (parte traseira + guia) - Light e Analog_01 ao vivo**: o botão
  **INFO** da barra superior abriu o painel em tela cheia com a traseira
  ilustrada (modelo S-6, ventilação, IEC/fusível/power, placa de série,
  conectores Input 1/2, Master Out L/R, Monitor Out L/R, USB MIDI e MIDI IN) e
  o guia em 3 colunas legível nas duas skins (texto escuro no Light, creme/
  verde/marrom no Analog_01), com o botão **CLOSE** e **Esc** fechando e o
  botão INFO alternando de novo; a barra superior permaneceu acessível e o
  console/transporte não foram alterados. As imagens `backplate.png` foram
  geradas em 1820×1080 para `assets/ui3d` e `assets/ui3d-Analog_01` e
  embutidas no executável.

- **Numeros de pista em badge arredondado colorido - Light e Analog_01 ao vivo**: os numeros 1..6 ficaram dentro de um quadrado 18x18 de cantos arredondados preenchido com `skin3d::clipColourForTrack(index)` (a mesma funcao das faixas de clipes do Solo): no Light, quadrados escuros (#1b110c, #14365c, #0d4a3b, #5b1420, #3c2457, #3a322a) com numero creme; no Analog_01, quadrados vivos (displayGreen, azul, verde, coral, displayGreenBright e azul claro) com numero escuro; o nome foi deslocado ~7 px para a direita e continuou cabendo com o badge de entrada nas seis pistas; `--clips-selftest` passou (`OVERALL: OK`).

- **Amplificador como insert nao destrutivo (`AMP`) - Light e Analog_01 + auto-testes**: `--amp-selftest` passou (`OVERALL: OK`): modelos default a 220 Hz com amp 0.25 - CLEAN rms 0.2087/pico 0.311, CRUNCH 0.4429/0.669, LEAD 0.5715/0.890, BASS 0.2196/0.348 (|DC| ~0, L/R idênticos); bypass copiou a entrada com diff 0.00000000; CAB atenuou 8 kHz de rms 0.17125 para 0.02326; GAIN 0.20->0.90 subiu 0.0291->0.3034; MASTER 0.20->0.85 subiu 0.1448->0.8833; TREBLE 0->1 em 4 kHz 0.0335->0.2264; BASS 0->1 em 100 Hz 0.0453->0.1805; o helper de insert `processStereoSum` (soma L+R -> mono) bateu exatamente com o `process` direto (diff L/R 0.00000000). No app ao vivo em projeto temporário com `Pista 1.wav` de seno 220 Hz (rms cru 0.1768): um `.rec` schema 4 legado com `inputSource=12` (CRUNCH) e sem `ampModel` carregou convertido para `inputSource=11` + `ampModel=1`, badge `AMP` e painel `CH 1 / AMP: CRUNCH`; o dropdown mostrou **INPUTS / INSTRUMENTS / DRUMS / AMPS** com uma única opção `AMP` (dica `insert`); o EXPORT gerou `AmpInsertTest (mix).wav` com rms 0.52784/pico 0.9100, enquanto **BYPASS** ligado gerou `AmpInsertTest (mix) 2.wav` com rms 0.31825/pico 0.4418 e, após trocar a fonte do canal 1 para `IN1`, o export `AmpInsertTest (mix) 3.wav` saiu com o mesmo hash SHA-256 do bypass (2EA82DCDE908..., mesmo rms/pico), confirmando que o bypass é o sinal cru; o `Pista 1.wav` original permaneceu intacto (SHA-256 5B9B3DC5F4C6... antes e depois). O `.rec` foi salvo como schema 5 com `inputSource=11`, `ampModel=1`, `ampGain=0.55`, `ampBypass=true`. Selecionar `AMP` no canal 2 abriu o painel em `CH 2` com `CLEAN` ativo (`ampModel=0`); clicar em `CRUNCH` mudou o painel para `AMP: CRUNCH` e salvou `ampModel=1`; o painel completo (cabeçote, linha CLEAN/CRUNCH/LEAD/BASS, knobs, IN1/IN2, CAB, BYPASS e cartão do modelo) ficou legível. `--clips-selftest` também passou (`OVERALL: OK`). O painel completo também foi conferido no skin Analog_01 (CH 2 / AMP: CRUNCH). Depois do ajuste visual, o painel foi reaberto nas duas skins: area dos knobs com 78 px de altura (antes 138), knobs centralizados horizontalmente e com ponteiros todos em creme (sem cores), gabinete com 160 px de altura (antes 190) e cabecote com 282 px (antes 372), com os controles inferiores subindo 90 px. Num segundo ajuste visual, a alca superior foi removida, o gabinete passou a 132 px de altura, o cabecote a 254 px (topo em y=200) e os controles inferiores subiram mais 42 px; painel reaberto nas duas skins sem sobreposicoes. O ponto vermelho do canto superior direito do cabecote tambem foi removido e o painel foi conferido novamente no Light. O teste automatizado não injetou sinal analógico na entrada física para gravar uma take; a captura crua é gravada antes do `AmpSim` no mesmo callback e o insert foi validado no export offline com o WAV original preservado.


- **Tema Light retirado temporariamente (Analog_01 fixo) - verificação ao vivo**: no build Release, `TR-256.exe --allow-multiple --skin light --project-folder <temp>` abriu direto no tema **Analog_01** (fundo escuro, knob/faders/badges escuros e waveform marrom), ou seja, `--skin light` foi aceito mas ignorado. O botão **SETTINGS** abriu a janela sem a seção **INTERFACE SKIN** (sem botões `LIGHT`/`ANALOG_01`): ficaram apenas `SETTINGS`, driver/dispositivo/canais/sample rate/buffer, a seção **MIDI INPUT** e `CLOSE`, com o layout preenchido corretamente. No código, `currentSkin` inicia em `Analog_01`, `setActiveSkin` força `Analog_01`, `readPersistedSkin` ignora `skin.txt` (inclusive `light`) e `persistSkin` grava `Analog_01`; `AudioSettingsWindow` não recebe mais callbacks de skin e `MainComponent::setSkin`/`onSkinChanged` foram removidos. O projeto temporário e os arquivos de áudio não foram alterados; `--amp-selftest` e `--clips-selftest` passaram (`OVERALL: OK`). Os assets Light e os ramos de desenho dormentes permanecem no repositório para a reconstrução posterior do tema.

- **Painel INFO removido - verificação ao vivo**: o botão **INFO** sumiu da barra superior (a direita ficou `UNDO/REDO`, `MONITOR`, `LYRICS`, `PROJECT`, `EXPORT`, `SETTINGS`); o console abriu normal no Analog_01 em projeto temporário, sem painel traseiro/guia e sem atalho `Esc` para INFO. `InfoPanel.h/.cpp`, `MainComponent::toggleInfoPanel/setInfoPanelOpen/infoPanelOpen`, `Toolbar::infoButton/onInfoToggled/setInfoPanelOpen` e `skin3d::infoBackplate` foram removidos; os assets `assets/ui3d/backplate.png` e `assets/ui3d-Analog_01/backplate.png` saíram do repositório e do BinaryData. Build Release OK; `--amp-selftest` e `--clips-selftest` passaram (`OVERALL: OK`).

- **Menu de contexto da pista na posição do clique**: `MainComponent::trackContextMenu` deixou de ancorar o popup na faixa inteira da pista (`withTargetComponent(stage->strips[index])`, que abria o menu no canto inferior esquerdo) e passou a usar `withTargetScreenArea` na posição atual do mouse (`Desktop::getMousePosition()`) com direção preferida para baixo e altura padrão de 21 px. No build Release, clicar com o botão direito no nome da pista 1 em projeto temporário abriu o menu (`Import WAV into this track...`, `Clear track`, `Amp simulator panel`) imediatamente abaixo do cursor, junto ao nome da pista, em vez do rodapé do console; o restante do layout e os itens do menu não mudaram. `--amp-selftest` e `--clips-selftest` passaram (`OVERALL: OK`).

- **Atalhos de teclado `Esc` (STOP) e `1`..`6` (armar canais) - ao vivo**: no build Release em projeto temporário, pressionar `1` deixou o botão GRAVAR da pista 1 aceso (armada); pressionar `1` de novo desarmou; pressionar `2`, `3`, `4`, `5` e `6` armou cada pista correspondente (pistas 2-6 acesas, pista 1 apagada). Com a pista 1 armada, `Espaço` iniciou o PLAY e o contador avançou; pressionar `Esc` parou o transporte e voltou o contador para `00:00:00` (mesmo caminho do botão STOP, incluindo finalização de take em gravação). As teclas de armamento usam debounce por tecla segurada (não alternam em auto-repeat), não geram passo de undo/redo e são ignoradas durante a gravação. `--amp-selftest` e `--clips-selftest` passaram (`OVERALL: OK`).

- **SETTINGS movido para o painel lateral - ao vivo**: no build Release em projeto temporário, clicar em **SETTINGS** na barra superior abriu o painel lateral direito (441x1080, arte `Painel-lateral.png`, canvas 2261x1080) com o seletor de áudio do JUCE completo e legível (Audio device type ASIO, Universal Audio Volt, Monitor L/R, Input 1/2, 44100 Hz, 512 samples, Control Panel e Reset Device), a seção **MIDI INPUT** (combo `Q Mini`, `REFRESH`, status `MIDI: Q Mini`) e os cartões informativos; o botão SETTINGS ficou aceso e não abriu mais janela separada. O `X` no topo do painel fechou o drawer e a janela voltou à largura do console; clicar novamente em SETTINGS reabriu o mesmo painel com os dispositivos e o MIDI preservados. `AudioSettingsWindow.h/.cpp` foram removidos e substituídos por `SettingsPanel.h/.cpp`; `MainComponent` ganhou `settingsPanelOpen`/`toggleSettingsPanel`/`setSettingsPanelOpen` (mutuamente exclusivo com PROJECT/LYRICS/AMP) e `Toolbar::setSettingsPanelOpen` acende o botão. Build Release OK; `--amp-selftest` e `--clips-selftest` passaram (`OVERALL: OK`).Ajuste posterior: os rótulos do AudioDeviceSelectorComponent passaram a usar Rubik 12,6 px (reaplicado em `refreshMidiInputs`, `refreshThemeColours`, `resized` e no timer), mantendo os combos com a mesma largura e afastando "Active output channels:" / "Active input channels:" da margem esquerda (início do texto ~13 px de tela mais à direita, sem cortes).

- **Ícones na barra superior (SETTINGS em engrenagem e UNDO/REDO em setas curvas) - ao vivo**: no build Release em projeto temporário, o botão **SETTINGS** deixou de exibir o texto e virou um botão-ícone compacto (32x26 lógicos) com **engrenagem vetorial de 8 dentes** (ícone 18x18, furo central); **UNDO** e **REDO** também viraram botões-ícone compactos com **setas curvas espelhadas** (a de UNDO curva para a esquerda e a de REDO para a direita, com ponta no topo), mantendo o mesmo preenchimento cinza claro/contorno dos demais botões e o estado desabilitado mais claro. O grupo direito da barra ficou `UNDO REDO MONITOR LYRICS PROJECT EXPORT [engrenagem]`, sem qualquer texto nos três botões (nomes nos tooltips). Com o histórico vazio, UNDO/REDO apareceram apagados; ao arrastar o knob HIGH da pista 1, o UNDO acendeu (ícone escuro) e o REDO continuou apagado; clicar no UNDO desfez a edição (UNDO apagou, REDO acendeu) e clicar no REDO refez (UNDO voltou a acender). Clicar na engrenagem abriu o painel lateral SETTINGS com o botão aceso (contorno escuro espesso) e clicar de novo na engrenagem fechou o painel, voltando o botão ao estado normal. Os demais botões de texto e a pílula de BPM não mudaram. Em `Toolbar.h/.cpp`, `ToolbarButton` ganhou `Icon { none, gear, undo, redo }` e os desenhos vetoriais `paintGearIcon` e `paintCurvedArrowIcon` (ângulos de `Path::addCentredArc` medidos a partir das 12h). Build Release OK; `--amp-selftest` e `--clips-selftest` passaram (`OVERALL: OK`).

- **Undo/redo persistente entre sessões (parâmetros e takes com áudio/camadas) - ao vivo**: no build Release em projetos temporários, (1) parâmetro: arrastar o knob HIGH da pista 1 (eqHigh 0,623641 -> 0,720788), aguardar o autosave e fechar pelo caminho normal (`WM_CLOSE`) gravou `History/undo-history.json` (schema 1, `undo=1`, `redo=0`, `undo[0].state` com 0,623641 e `current` com 0,720788) e o `.rec`; ao reabrir, o UNDO apareceu aceso, clicar no UNDO restaurou o `.rec` para 0,623641 e deixou REDO aceso (`undo=0, redo=1`); fechar já desfeito e reabrir manteve o REDO aceso; clicar no REDO voltou o `.rec` para 0,720788 (`undo=1, redo=0`). Num fechamento rápido (120 ms após outro arrasto, antes do autosave de 0,8 s), o destrutor gravou tanto o `.rec` (eqHigh 0,817935) quanto o histórico (`undo=2`, `current` 0,817935, `undo[1]` 0,720788), confirmando o flush no fechamento. (2) Take nova em pista vazia: gravar 63,92 s na pista 1 gerou `Pista 1.wav` (16.914.536 bytes) e `History/undo-history.json` com `undo[0]` = base vazia (`present=true` sem `audioFile`) e `current` = base com `audioFile` `dbb7ba47b69b23b3328333f3deb29add.wav` (16.914.536 bytes em `History/audio/`); fechar e reabrir manteve o UNDO aceso, o UNDO removeu clipe/duração 0/`Pista 1.wav` (copiada para `Backups/Pista 1 anterior 2026-12-26 09-03-09.wav`), manteve `redo=1` com o WAV no `History/audio/`; fechar desfeito e reabrir manteve o REDO aceso, o REDO recriou `Pista 1.wav` (16.914.536 bytes, clipe layer 0, dur 63,924535 s) e um segundo UNDO na mesma sessão removeu a base de novo (marcador de base vazia do `current` persistido). (3) Take em camada (overdub): com a base restaurada, gravar 2,37 s na pista 1 gerou `Pista 1 camada 1.wav` (626.792 bytes) e `clips=2/layers=1`; o histórico ficou com `undo=2`, `current` com base (`dbb7ba47...wav`) + camada 1 (`233a466eb48c17b3985226c223b5ccb5.wav`, `fileName="Pista 1 camada 1.wav"`) e `undo[1]` com a base + marcador `present=false` da camada 1; fechar/reabrir e clicar no UNDO removeu a camada 1 (`Pista 1 camada 1.wav` apagada do projeto, `clips=1/layers=0`, base preservada, `redo[0]` com a camada 1 em `present=true`); fechar desfeito e reabrir manteve o REDO, que recriou `Pista 1 camada 1.wav` (626.792 bytes, `layers=1`, offset 0, `clips=2`, `undo=2, redo=0`). A pasta `History/audio/` manteve só os dois WAVs únicos (base e camada) graças ao dedupe por hash. `--amp-selftest` e `--clips-selftest` passaram (`OVERALL: OK`). Correção durante a verificação: `isSafeHistoryAudioFileName` validava a extensão `.wav` junto com o radical hexadecimal e rejeitava os próprios arquivos (`w`/`v`), fazendo o histórico com áudio ser descartado ao abrir; passou a validar só o radical hexadecimal antes de `.wav`.

- **Seletor de BPM mais estreito e canais padrão `Ch 1`..`Ch 6` - ao vivo**: no build Release em projeto temporário novo (`ChDefaultTest`, pasta vazia), o seletor **− 120 BPM +** abriu com 128 px lógicos de largura (antes 156 px), com o texto `120 BPM` centralizado e sem cortes entre as zonas de −/+; clicar em **+** levou a **121 BPM** (destaque de hover/pressionado na zona +) e clicar em **−** voltou a **120 BPM**. As seis pistas apareceram na barra/console como **Ch 1**, **Ch 2**, **Ch 3**, **Ch 4**, **Ch 5** e **Ch 6**, e o `.rec` salvo ao fechar gravou esses nomes (`tracks: Ch 1, Ch 2, Ch 3, Ch 4, Ch 5, Ch 6`, BPM 120). Projetos existentes continuam com os nomes salvos no `.rec` (a mudança está só em `ProjectState::defaultTrackName`, usado ao criar projeto/pista sem nome). `--amp-selftest` e `--clips-selftest` passaram (`OVERALL: OK`).

- **Packs de bateria trocados pelos samples da pasta `Drums` - autoteste e ao vivo**: os 46 WAVs 24-bit estéreo 44,1 kHz de `Arquivos Multitrack/Samples/Drums` foram mixados para mono, normalizados por peça (pico-alvo 0,45–0,90), convertidos para FLAC mono 16-bit 44,1 kHz e embutidos em cinco novos `TR256PK1` em `assets/samples/`: `kick.pack` (5 amostras/10 zonas, ~326 KB; 35/36 = `Kick_v1..v5`), `snare.pack` (14/14, ~784 KB; 37 = `CrossStick_v1..2`; 38 = `SnareChost_v1..2` em velocidades baixas + `Snare_v1..5`; 40 = `SnareOpen_v1..5`), `hihat.pack` (8/8, ~899 KB; 42 = `HHC_v1..3`; 44 = `HHF_v1..2`; 46 = `HHO_v1..3`), `toms.pack` (9/18, ~768 KB; 41/43 = `Tom3_v1..3`; 45/47 = `Tom2_v1..3`; 48/50 = `Tom1_v1..3`) e `cymbals.pack` (10/14, ~1.964 KB; 49 = `Crash1`; 57 = `Crash2`; 52/55 = `Crash3`; 51/59 = `RideEdge`; 53 = `RideBell`), com camadas de velocidade sobrepostas para variação natural. `--drums-selftest` passou (`OVERALL: OK`): pacotes decodificados com 46 amostras/64 zonas; notas GM mapeadas soaram (KICK 35=0,76/36=0,83; SNARE 37=0,72/38=0,60/40=0,46; HI-HAT 42=0,62/44=0,18/46=0,70; TOMS 41=0,81/43=0,45/45=0,85/47=0,85/48=0,80/50=0,80; CYMBAL 49=0,70/51=0,55/52=0,76/53=0,45/55=0,76/57=0,68/59=0,57) e as não mapeadas ficaram em silêncio; caudas one-shot após Note Off (kick 0,6216; snare 0,1368; hi-hat aberto 0,4657; tom 0,2140; crash 0,5771); velocidade kick 0,25=0,4819 vs 0,95=0,8895 e snare 0,2861 vs 0,7890; round-robin do kick com 3 picos distintos em 8 hits; choke do hi-hat aberto por 42 e 44 (1 voz restante após 0,10 s); padrão de bateria completa KICK=0,889, SNARE=0,789, HI-HAT=0,695, TOMS=0,833, CYMBAL=0,788. `--sampled-selftest`, `--amp-selftest` e `--clips-selftest` também passaram (`OVERALL: OK`); `Main.cpp` (contagens esperadas do autoteste) e `assets/samples/CREDITS.txt`/README atualizados.

- **Afinador cromático acima do amp - autoteste e ao vivo**: o painel **AMP SIMULATOR** ganhou o cartão **TUNER** (373 x 108 px lógicos em y=188..296) acima do cabeçote, que desceu com os controles/knobs/botões/info do painel em 110 px (cabeçote em y=310, knobs em y=329, botões IN1/IN2/CAB/BYPASS em y=616, cartão de modelo em y=674). `--tuner-selftest` passou (`OVERALL: OK`): silêncio = sem sinal/pitch (`rms=0,000000`); A4 440 Hz em 48 kHz = A4/440,250 Hz/+0,98 cents/conf 1,00; E2 82,41 Hz em 44,1 kHz = E2/82,409 Hz/+0,04 cents; E2 +17 cents com harmônicos = E2/83,222 Hz/+17,04 cents; B3 246,94 Hz com harmônicos = B3/246,963 Hz/+0,15 cents; A2 110 Hz com harmônicos = A2/110,005 Hz/+0,07 cents; seno muito baixo (0,0005) = sem sinal (`rms=0,000353`); nomes científicos 60=C4/61=C#4/69=A4/70=A#4/inválido=--. No build Release ao vivo em projeto temporário, escolher **AMP** no canal 1 abriu o painel com o cartão **TUNER** acima do cabeçote mostrando `IN 1`, `--`, `NO SIGNAL` e o medidor `-50 -25 0 +25 +50` com a faixa central verde e a agulha apagada no centro; clicar em **IN 2** deixou o botão IN 2 ativo e o cabeçalho do afinador mudou para `IN 2`; clicar em **IN 1** restaurou `IN 1`; o layout do cabeçote, knobs, botões, cartão de modelo e rodapé ficou sem sobreposições ou cortes, e a pasta/arquivos do projeto temporário não tiveram áudio alterado. A captura do tap de entrada cru (`copyLatestTunerInput` no callback) e a análise em tempo real pelo timer de 25 Hz não foram exercitadas com sinal físico de guitarra (mesma limitação dos testes de amp); o detector foi validado com tons sintéticos no autoteste e o cartão/estado/roteamento IN1/IN2 ao vivo. `--amp-selftest`, `--clips-selftest` e `--drums-selftest` também passaram (`OVERALL: OK`).

- **Chorus + delay pos-amp (POST-AMP FX) - autoteste, painel e export ao vivo**: `AmpPostFx` foi adicionado depois do `AmpSim` em `AudioEngine` e no `MixdownExporter`, com knobs **CHORUS** (`ampChorus`, padrao 0.30) e **DELAY** (`ampDelay`, padrao 0.20) no cartao **POST-AMP FX** (y=862..1008) abaixo do cartao de modelo no painel AMP, persistidos no `.rec` e no undo/redo. `--amp-selftest` passou (`OVERALL: OK`) incluindo a secao `[Post-amp chorus + delay]`: mixes zero deixam o sinal intacto (diff 0.00000000), chorus (mix 0.80) modula e abre estereo (diff vs seco 0.2000, L/R 0.25998), delay (mix 0.80, impulso 0.5) mantem o seco no sample 0 e gera ecos em 260 ms L e 320 ms R com pico 0.288 cada (cross-talk <0.01), `reset()` zera residuos (0.000000) e os mixes padrao ficam finitos/estereo (L/R 0.09749, pico 0.272). No painel ao vivo em projeto temporario (`ChDefaultTest`), abrir o AMP mostrou o cartao **POST-AMP FX** com os knobs CHORUS/DELAY sem sobreposicoes ou cortes; arrastar o knob DELAY do canal 2 alterou `ampDelay` de 0.20 para 0.419668 e o autosave gravou o valor no `.rec`, mantendo `ampChorus=0.30`. No export ao vivo (`PostFxTest`, copia temporaria com `Pista 1.wav` seno 0.25 em 2 s, `inputSource=11`, `ampModel=1`/CRUNCH, `ampBypass=false`): com chorus/delay em 0 o mix `PostFxTest (mix) 7.wav` saiu com pico 0.910052, rms 0.527852, L/R diff 0 e SHA-256 de arquivo `7F1F00A37BBC144B...`; com chorus 0.30 e delay 0.20 o mix `PostFxTest (mix) 8.wav` saiu diferente, com pico 0.905522, rms 0.504578, L/R diff 0.423113 e SHA-256 `1CCA96050E2EE086...`; com `ampBypass=true` o export continuou sendo o sinal cru (pico 0.441836, rms 0.318255, L/R diff 0, SHA-256 `214FA679D60069D1...`) e o `.rec`/WAV cru original nao foram alterados. Durante a verificacao, `MixProcessor` foi corrigido para passar L/R separados nas pistas AMP (antes colapsava para mono e zerava a largura estereo do chorus); a lei de pan mono e o nivel do amp sem FX ficaram iguais (pico/rms do export sem FX inalterados). `--tuner-selftest`, `--clips-selftest` e `--drums-selftest` tambem passaram (`OVERALL: OK`).

- **Textos abaixo do cabecote do amp removidos - ao vivo**: `AmpPanel::paint` deixou de desenhar as duas linhas de aviso que ficavam entre o cabecote (`y=390..644`) e o divisor dos racks (`y=704`): `Raw input is recorded; AMP is applied on monitor, playback and export.` (y=658) e `Select AMP in the source menu, then choose the type above.` (y=676). O restante do painel (INPUT/CABINET-BYPASS, seletor de tipo, tuner, cabecote, racks CHORUS/DELAY e rodape) manteve as mesmas posicoes; no build Release ao vivo em projeto temporario (`PostFxDefaultTest`), o painel AMP abriu sem nenhum texto entre o cabecote e o divisor `POST-AMP FX`, sem sobreposicoes ou cortes. `--clips-selftest` e `--amp-selftest` passaram (`OVERALL: OK`). README atualizado.

- **Cor do canal em 12 opções predefinidas (quadradinho do número) - autotestes e ao vivo**: o badge 18x18 com o número do canal virou o componente clicável `ChannelColourBadge` (o desenho saiu de `TrackStrip::paint`), que abre via `juce::CallOutBox` o `ChannelColourPalette` (grade 6x2, título `CHANNEL n COLOUR`, 12 swatches de 28 px com tooltip pelo nome e visto na cor atual; `LookAndFeel` ganhou `drawCallOutBoxBackground` no mesmo cartão escuro dos popups). As 12 cores em `skin3d::channelColourForIndex/Name` são: 0 Green, 1 Blue, 2 Aqua, 3 Coral, 4 Mint, 5 Sky (os seis defaults históricos das pistas 1..6), 6 Orange, 7 Yellow, 8 Violet, 9 Pink, 10 Cyan e 11 Cream. A escolha é gravada no átomo `TrackParameters::channelColour` (`TrackSettings::channelColour`, clamp 0..11), persistida como campo opcional `channelColour` dentro de `parameters` no `.rec` (schema 5 continua; ausente em projeto antigo usa o índice da pista 0..5, mantendo a cor padrão) e passa pelo undo/redo; o mesmo índice colore os clipes da pista no Solo (`syncClipOverlay`). Ao fechar o callout (escolha, clique fora ou `Esc`) o destrutor da paleta chama `onPaletteDismissed` -> `onEditFinished` para devolver o foco do teclado à janela principal. O `--clips-selftest` passou (`OVERALL: OK`) com a nova seção `[Channel colours]`: 12 cores distintas e nomeadas (count=12), defaults legados das pistas 1..6 iguais aos índices 0..5 e clamp de -5/99, defaults por pista, round-trip de `channelColour` no JSON (11 e 9 preservados, índice 99 limitado a 11) e JSON legado schema 4 sem o campo caindo nos índices 0..5. No build Release ao vivo em projeto temporário (`PostFxDefaultTest`): o badge da pista 1 (verde, índice 0) abriu o callout com 12 swatches e visto no Green; escolher Orange gravou `channelColour=6` no `.rec` (track 2..6 = 1,2,3,4,5), Violet gravou 8 e Cyan gravou 10; fechar e reabrir o projeto manteve a pista 1 em Cyan (visto no badge e na linha de clipe do Solo, ao ligar o S da pista 1, com o contorno do clipe em ciano). Undo pelo botão da barra levou 10 -> 6 e redo 6 -> 10; com foco devolvido pelo callout, o Ctrl+Z real (scan codes) também voltou 10 -> 6 sem clicar na janela; cancelar o seletor com `Esc` manteve os atalhos funcionando (`End` levou o contador a `00:02:00`). `--amp-selftest`, `--tuner-selftest`, `--drums-selftest` e `--sampled-selftest` também passaram (`OVERALL: OK`). README (mesa de mixagem, formato `.rec`, autotestes e tabela de arquivos) atualizado.

- **Atalhos Home/End para inicio/fim da gravacao - ao vivo**: `MainComponent::keyPressed` passou a tratar `juce::KeyPress::homeKey` e `endKey`: **Home** leva o playhead para `0` e **End** para `engine.getTimelineLengthSeconds()` (fim da gravacao/linha do tempo); parado ou pausado usam a linha do tempo inteira, durante o PLAY o alvo e limitado ao trecho IN/OUT ativo (`getEffectiveRangeStart/End`), e durante a gravacao sao ignorados (retornam tratado sem buscar). O salto so chama `engine.seekTo` quando o alvo difere do playhead e nao altera o undo/redo. No build Release ao vivo em projeto temporario (`PostFxDefaultTest`, 2,0 s de audio): o contador comecou em `00:00:00`, **End** levou a `00:02:00` e **Home** voltou a `00:00:00`, com o playhead da waveform acompanhando. `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). README (secao de atalhos) atualizado.

- **Racks pos-amp separados, INPUT/CABINET-BYPASS acima do tipo e descricao removida - autotestes e ao vivo**: o painel **AMP SIMULATOR** foi reorganizado em 441x1080: abas CH 1..6 em y=94, rotulos **INPUT** / **CABINET / BYPASS** em y=132 e botoes **IN 1**/**IN 2**/**CAB**/**BYPASS** em y=148 (acima do seletor de tipo), linha `CHANNEL n` / `AMP: modelo` em y=200, botoes **CLEAN/CRUNCH/LEAD/BASS** em y=222, cartao **TUNER** em y=268..376 (com o cabecote descido para y=390..644 e knobs GAIN/BASS/MID/TREBLE/PRESENCE/MASTER em y=409), textos em y=658/676, cabecalho **POST-AMP FX** em y=714 e dois racks separados: **CHORUS** (y=736..868) com 3 knobs de 42 px **RATE**/**DEPTH**/**MIX** mais botao **ON/OFF** 58x22 no cabecalho e **DELAY** (y=880..1012) com 4 knobs **TIME**/**FDBK**/**TONE**/**MIX** mais botao **ON/OFF**; o cartao de descricao do modelo e o texto `MODEL:` foram removidos (ficam so as duas linhas de aviso e o rodape). O `AmpPostFx` passou a expor os parametros principais e enable por rack (`ampChorusOn` true, `ampChorus` 0.30, `ampChorusRate` 0.0714 -> 0,1..5 Hz, `ampChorusDepth` 0.75 -> 0..6 ms; `ampDelayOn` true, `ampDelay` 0.20, `ampDelayTime` 0.2381 -> 60..900 ms com +60 ms no R, `ampDelayFeedback` 0.40 -> 0..0,9, `ampDelayTone` 0.5441 -> 0,8..8 kHz), todos suavizados por bloco, com anel de delay ampliado para 131.072 amostras/canal e `readDelayed` em double (evita perder o primeiro eco em atrasos fracionarios como 260 ms); `TrackSettings`/`Parameters`/`.rec` (schema 5, campos opcionais) e o `MixdownExporter`/`AudioEngine` foram atualizados. `--amp-selftest` passou (`OVERALL: OK`) com a secao `[Post-amp chorus and delay racks]`: mix zero intacto (0.00000000), toggles ON/OFF com mixes 0.30/0.20 deixam o sinal intacto (0.00000000), chorus (mix 0.80) diff vs seco 0.2000/L/R 0.25998, DEPTH 0 fica mono (L/R 0.0000000) e DEPTH 1 abre 0.25998, RATE slow/fast difere 0.25998, delay padrao com impulso 0.5 mantem o seco no sample 0 e gera ecos em 260 ms L e 320 ms R com pico 0.288 cada (cross-talk <0.01), `reset()` zera residuos (0.000000), TIME 0 = 60 ms L/120 ms R e TIME 1 = 900 ms L/960 ms R com pico 0.288 em cada, FDBK 0 vs max muda o 2o eco (0.0000 vs 0.079), TONE em seno de 6 kHz (delay 144 ms, fb 0.80) da rms 0.1698 no escuro (0.8 kHz) vs 0.2311 no brilhante (8 kHz), e os defaults ficam finitos/estereo (L/R 0.11091, pico 0.273); `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` tambem passaram (`OVERALL: OK`). No build Release ao vivo em projeto temporario (`PostFxTest`): o painel abriu com o bloco INPUT/CABINET/BYPASS acima do seletor, sem cartao de descricao e com os racks CHORUS/DELAY sem sobreposicoes ou cortes; clicar nos toggles gravou `ampChorusOn=false`/`ampDelayOn=false` e a UI mostrou `OFF`, titulo escurecido e dica `BYPASSED - AFTER AMP WHEN ENABLED`; religar e arrastar os 7 knobs atualizou o `.rec` por autosave para `ampChorusRate=0.2656`, `ampChorusDepth=0.8736`, `ampChorus=0.4412`, `ampDelayTime=0.3970`, `ampDelayFeedback=0.5236`, `ampDelayTone=0.6500`, `ampDelay=0.3236` com os dois enables `true`. No export ao vivo com o amp CRUNCH: com os dois racks em OFF o mix `PostFxTest (mix) 9.wav` saiu identico ao amp sem FX (pico 0.910052, rms 0.527852, L/R diff 0, SHA-256 `7F1F00A37BBC144B...`), e com os dois ON nos valores arrastados o mix `10.wav` saiu finito/estereo e diferente (pico 0.903358, rms 0.418074, L/R diff 0.714602, SHA-256 `2E94514BC84635D9...`). Em copia temporaria de projeto schema 5 sem os campos novos (`PostFxDefaultTest`, so `ampChorus=0.30`/`ampDelay=0.20`), o app carregou os defaults (`On=true`, rate 0.0714, depth 0.75, time 0.2381, fb 0.40, tone 0.5441) e o export saiu com pico/rms equivalentes ao padrao anterior (hash `99347D5E738C8043...`; diferenca maxima de 1023 LSB em 24 bits / ~0,000122 em relacao a referencia `1CCA96050E2EE086...`, inaudivel, devida ao interpolador double e mapeamento normalizado). O WAV cru da pista nao foi alterado pelas acoes de painel/knob/export.

- **Painel de exportacao com Mix e Stems crus do mesmo comprimento - ao vivo**: o botao **EXPORT** da barra passou a abrir o painel lateral `ExportPanel` (441x1080 no mesmo slot de PROJECT/LYRICS/AMP/SETTINGS, exclusivo com eles, botao da barra aceso) com as abas **MIX**/**STEMS**, cartao de descricao do formato, pasta de destino pre-configurada em `<projeto>/mix` ou `<projeto>/stem`, **CHOOSE FOLDER** (dialogo nativo de pastas) e **USE DEFAULT**, botao **EXPORT MIX**/**EXPORT STEMS**, barra de progresso e status; a pasta personalizada e lembrada por formato no projeto atual e resetada ao trocar de projeto. No `Audio/Exporter` foi adicionado `StemExporter` (thread propria): le `AudioEngine::readTracksBlock` cru na timeline inteira (0..fim, sem IN/OUT, sem EQ/compressor/amp/chorus/delay/fader/pan/reverb/master/mute/solo e sem fades), escreve 6 WAVs 24-bit estereo na taxa do engine (`Pista N - <nome da pista>.wav`) com o mesmo total de amostras (silencio nas pistas vazias/curtas), usando arquivos `.part` e movendo para os nomes finais so no fim (erro/cancelamento apaga os `.part` e preserva stems anteriores). No build Release ao vivo em projeto temporario (`StemExportTest`, copia de `PostFxDefaultTest` com `Pista 1.wav` seno 16-bit 0,25 em 2 s/88.200 frames, `ampModel=CRUNCH` + chorus/delay/amp ativos, pistas 2..6 vazias): clicar em **EXPORT** abriu o painel em MIX com a pasta `...\StemExportTest\mix` e status inicial; **EXPORT MIX** gerou `mix/StemExportTest (mix).wav` e o painel mostrou o status verde do mix exportado; **STEMS** trocou a pasta para `...\StemExportTest\stem` e **EXPORT STEMS** gerou 6 arquivos `Pista 1 - Guitar.wav` .. `Pista 6 - Extra.wav`, todos 24-bit estereo 44,1 kHz com **88.200 frames** (mesmo comprimento), `Pista 1 - Guitar.wav` com pico 0,25/rms 0,176771 identico amostra a amostra ao `Pista 1.wav` cru (diferen?a maxima 0,0; sem amp/FX/fader), e as 5 pistas vazias com pico 0,0; o painel mostrou `Stems exported: 6 WAVs`. **CHOOSE FOLDER** abriu o dialogo nativo de diretorios na pasta de destino atual e `Esc` cancelou mantendo a pasta padrao. Os arquivos `.part` nao ficaram na pasta `stem/`. `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). README (exportacao, projeto/arquivos, interface e tabela de arquivos) atualizado.

- **Setas para mover canais de posi??o (troca com o vizinho) - ao vivo**: cada `TrackStrip` ganhou dois bot?es vetoriais de 22x13 px l?gicos (`ChannelMoveButton`) logo abaixo do recesso de nome/entrada (y=102..115, 10 px entre as setas, acima dos knobs INPUT/HPF), com seta esquerda/direita, tooltip, hover e seta apagada/desabilitada na primeira/?ltima posi??o. O clique chama `MainComponent::moveChannel(slot, direction)`, que troca os dois canais inteiros: `project.tracks[a] <-> project.tracks[b]` (nome, cor, clips, camadas, `file`), os `TrackParameters` (fonte, knobs, fader, pan, arm/mute/solo, EQ, amp/FX) e `AudioEngine::swapTrackSlots` (TrackAudio, camadas extras, clipes e `baseFileNames` sob `structuralLock`, resetando AmpSim/AmpPostFx). Os WAVs no disco n?o s?o renomeados: o campo `file` do `.rec` identifica o WAV base do canal (`Pista N.wav`) e viaja com ele; camadas novas usam o nome base do canal (`defaultLayerFileNameForBase`) para n?o colidir, `loadProject` carrega pelo `file` de cada pista e `applyHistoryState` chama `engine.reorderTracksByBaseFiles` antes dos snapshots de ?udio para undo/redo (inclusive carregado do hist?rico persistido). A troca ? bloqueada durante grava??o/exporta??o/salvamento com aviso no status. No build Release ao vivo em projeto tempor?rio (`MoveChannelTest`, c?pia de `StemExportTest`): os bot?es apareceram sob o nome em todos os 6 canais (seta esquerda apagada no 1 e direita apagada no 6); clicar na seta direita do canal 1 trocou `Guitar` (ciano, Pista 1.wav, 2 s de ?udio, amp/FX) com `Vocals` (azul, Pista 2.wav vazia), e o `.rec` passou a mostrar `[Vocals/Pista 2.wav/cor 1, Guitar/Pista 1.wav/cor 10, Bass, Drums, Keys, Extra]` com clips/dura??o acompanhando Guitar; clicar na seta direita do canal 2 moveu `Guitar` para a posi??o 3 (`Vocals, Bass, Guitar, Drums, Keys, Extra`). Ctrl+Z duas vezes voltou ? ordem original (`Guitar, Vocals, Bass...`) e Ctrl+Y duas vezes refez (`Vocals, Bass, Guitar, Drums, Keys, Extra`) com o `.rec` e a UI atualizados. Com essa ordem, exportar **STEMS** gerou `Pista 1 - Vocals.wav` (sil?ncio), `Pista 2 - Bass.wav` (sil?ncio), `Pista 3 - Guitar.wav` com pico 0,25 (id?ntica amostra a amostra ao `Pista 1.wav` cru, diferen?a 0,0), `Pista 4 - Drums.wav`, `Pista 5 - Keys.wav` e `Pista 6 - Extra.wav` (sil?ncio), todas com 88.200 frames 24-bit est?reo 44,1 kHz. Fechar e reabrir o projeto manteve a ordem e os ?udios (novo export de stems repetiu `Pista 3 - Guitar.wav` com pico 0,25), e Ctrl+Z/Ctrl+Y depois de reabrir desfez/refez a troca usando o hist?rico persistido. `--clips-selftest` passou (`OVERALL: OK`) incluindo a nova se??o `[Channel order]`; `--amp-selftest`, `--tuner-selftest`, `--drums-selftest` e `--sampled-selftest` tamb?m passaram. README (mesa de mixagem, projeto/arquivos, autotestes e tabela de arquivos) atualizado.

- **Setas de mover canal ajustadas - ao vivo**: em `TrackStrip::resized` as setinhas ficaram 2 px l?gicas mais baixas (topo em y=102, base em y=115, ainda acima dos knobs INPUT/HPF) e o espa?o entre elas aumentou de 4 para 10 px l?gicos (cada seta continua com 22x13 px, centralizadas sob o display de nome/entrada). No build Release o painel abriu com as setas mais pr?ximas da linha dos knobs e mais separadas entre si, sem sobreposi??o com o display de nome nem com os knobs; `--clips-selftest` passou (`OVERALL: OK`).

- **Setas de mover canal mais baixas e na largura dos knobs - ao vivo**: em `TrackStrip::resized` o par de setas (22x13 px cada) desceu para o topo em y=105 (base y=118, 7 px abaixo do display de nome/entrada) e o vao entre elas passou para 64 px logicos, ficando com largura total de 108 px (da largura da fileira INPUT/HPF: as setas ficam sobre as laterais externas dos dois knobs, com a esquerda terminando no centro do INPUT e a direita comecando no centro do HPF), sem sobreposicao com os knobs. No build Release as setas apareceram mais baixas e bem afastadas sob o display em todos os canais, mantendo a seta apagada nas pontas; `--clips-selftest` passou (`OVERALL: OK`).

- **Espaco entre as setas de mover canal reduzido - ao vivo**: o vao entre as setinhas passou de 64 para 48 px logicos (largura total 92 px, cada seta no centro de seus 22 px), mantendo o topo em y=105 (base y=118) e o par centralizado sob o display; as setas continuam proximas da largura da fileira INPUT/HPF, agora um pouco mais juntas e alinhadas sobre os knobs, sem sobreposicao. `--clips-selftest` passou (`OVERALL: OK`).

- **Botao AMP na barra superior - ao vivo**: o `Toolbar` ganhou o botao de texto **AMP** entre **MONITOR** e **LYRICS** (mesma pilula clara dos demais; tooltip `Open the amp simulator panel for the selected channel`), com `onAmpToggled` -> `MainComponent::toggleAmpPanel()` -> `setAmpPanelOpen(!ampPanelOpen, ampPanelTrack)`. O botao fica aceso (estado `toggled`) enquanto o painel AMP esta aberto, seja aberto por ele, pela escolha de `AMP` no dropdown do canal ou pelo menu de contexto, e apaga quando o painel fecha pelo proprio botao, pelo `X`, por troca de fonte ou pela abertura de PROJECT/LYRICS/EXPORT/SETTINGS (todos os fechamentos de `ampPanelOpen` agora chamam `toolbar.setAmpPanelOpen(false)`). No build Release ao vivo em projeto temporario (`MoveChannelTest`): o botao **AMP** apareceu entre MONITOR e LYRICS sem sobreposicao; clicar nele com o painel EXPORT aberto fechou o EXPORT e abriu o painel AMP para o canal atual (CH 1, com abas CH 1..6, tuner, cabecote e racks) deixando o botao aceso; clicar em **AMP** de novo fechou o painel e apagou o botao; abrir LYRICS/EXPORT tambem apagou o botao e trocar para AMP fechou o outro painel. `--amp-selftest`, `--clips-selftest`, `--tuner-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). README (abertura do painel AMP, lista de textos da interface e tabela de arquivos) atualizado.

- **Playhead e reproducao antes do IN com [--] desligado - ao vivo**: `MainComponent::applyTrimRangeToEngine` agora s? aplica `engine.setPlaybackRange(IN, OUT)` quando `waveformTrimOnlyPreference` (bot?o `[--]`) est? aceso; com `[--]` desligado envia `setPlaybackRange(0, 0)` (linha do tempo inteira), ent?o `play()`, o clamp do callback, o auto-stop, `seekToNormalised`, REW/FFW, Home/End (via `getEffectiveRangeStart/End`) e o scrub usam 0..fim mesmo com IN/OUT marcados; o callback `waveform.onTrimOnlyChanged` passou a chamar `applyTrimRangeToEngine()` imediatamente ao alternar o bot?o (e o tooltip do `[--]` foi atualizado). O mix export continua usando `project.trimStart/trimEnd` independentemente do `[--]`. No build Release ao vivo em projeto tempor?rio (`TrimPlayTest`, c?pia de `MoveChannelTest` com timeline de 2 s e `trimStart=1.0`/`trimEnd=1.5` no `.rec`, prefer?ncia `waveform-view.txt` em `off`): o projeto abriu com os marcadores IN/OUT vis?veis e `[--]` desligado; clicar na waveform em ~0,25 s deixou o playhead antes do IN e **Espa?o** iniciou o PLAY dali (contador `00:00:58` ainda antes do IN com status `Playing`, sem pular para 1,0 s), atravessou o IN e o OUT (`00:01:85` em `Playing` depois do OUT) e parou sozinho no fim da timeline (`00:02:00`, `Stopped`); o caminho com `[--]` aceso continua aplicando o range IN..OUT como antes (c?digo inalterado para `waveformTrimOnlyPreference=true`). `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). README (se??o `[--]`, REW/FFW, Home/End, IN/OUT e tabela WaveformPanel) atualizado.

- **Botões IN e OUT como toggles - ao vivo**: `MainComponent::setTrimInAtPlayhead` e `MainComponent::setTrimOutAtPlayhead` agora alternam: se o respectivo marcador já está ativo (`trimStartSeconds > 1e-6` / `trimEndSeconds > 1e-6`), o clique zera só aquele marcador, chama `applyTrimRangeToEngine()`, `syncWaveformMarkers()`, `updateMarkerUi()`, `markProjectDirty()` e mostra `IN cleared`/`OUT cleared` no status; caso contrário marca no playhead atual como antes. `WaveformPanel::setTrim` acende `markInButton`/`markOutButton` (`setActive`) enquanto o marcador correspondente está ativo (contorno coral) e os tooltips explicam que o segundo clique limpa o marcador; ao apagar o último marcador o `[--]` volta a ficar desabilitado. No build Release ao vivo (projeto temporário `TrimToggleTest`, cópia de `MoveChannelTest` com timeline de 2 s e `trimStart`/`trimEnd` zerados, `waveform-view.txt` em `off`): clique na waveform em ~0,81 s + clique em IN gravou `trimStart=1,719659`, acendeu IN (coral) e habilitou `[--]`; novo clique em IN gravou `trimStart=0` e apagou o botão; clique na waveform + OUT gravou `trimEnd=0,766439` com OUT aceso; novo clique em OUT zerou `trimEnd=0`; com IN (~0,52 s) e OUT (~1,30 s) ambos acesos, clicar em IN manteve `trimEnd=1,301024` e zerou `trimStart=0`, e clicar em OUT zerou `trimEnd=0`; reabrindo o projeto com `trimStart=0,620463`/`trimEnd=1,350507` salvos os dois botões reabriram acesos com `[--]` habilitado. `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). README (seção IN/OUT, tabela WaveformPanel e este log) atualizado.

- **Botões IN/OUT ativos em verde - ao vivo**: `WaveformPanel` passou a inicializar `markInButton` e `markOutButton` com `theme::colours::green` e `refreshThemeColours()` aplica `setAccentColour(theme::colours::green)` aos dois (antes `coral`); o accent do `MarkerButton` é usado somente quando `active`, então os botões inativos continuam com contorno neutro e os ativos (marcador presente) ficam com contorno e texto verdes. No build Release ao vivo em `TrimToggleTest` (trim salvo `trimStart=0,620463`/`trimEnd=1,350508`, `[--]` disponível): ao reabrir, IN e OUT estavam acesos em verde; clicar em IN apagou o marcador (`trimStart=0`, OUT mantido) e o botão IN voltou ao contorno neutro enquanto OUT continuou verde. `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). README (seção IN/OUT, tabela WaveformPanel e este log) atualizado.


- **Expansão para 12 canais em 2 bancos de 6 - ao vivo**: `numTracks` passou a **12** com `tracksPerBank = 6` e `numChannelBanks = 2` (`MixSettings.h`); toda a cadeia de áudio/mix/exportação/undo percorre os 12 canais (`Parameters`, `AudioEngine`, `MixProcessor`, `MixdownExporter` e `StemExporter`), o `.rec` subiu para **schema 6** com nomes `Ch 1`..`Ch 12`, arquivos `Pista 1.wav`..`Pista 12.wav` e cores 0..11 (projetos schema 1..5 de 6 pistas carregam os canais 7..12 nos padrões). O `Stage` mantém 12 `TrackStrip` (cada um usa o slot físico `index % 6` para geometria/knobs/faders/medidores) e exibe 6 por banco; na base da primeira e da última coluna visível foram adicionados dois `ChannelBankButton` (46 x 16 px lógicos, maiores que as setas de posição 22 x 13) que trocam o banco (`Channels 1-6` <-> `Channels 7-12`), desabilitam a seta sem banco no lado e resetam para 1-6 ao abrir o projeto; as teclas **1..6** agora armam/desarmam os seis canais do banco visível; o painel AMP ganhou as 12 abas **CH 1**..**CH 12** compactas em uma linha; o texto de STEMS/status passou a 12 WAVs. No build Release ao vivo em projeto novo (`Bank12NewTest`, pasta vazia): abriu no banco 1 com `Ch 1`..`Ch 6` (`Ch 1..12`/`Pista 1..12.wav`/cores 0..11 gravados no `.rec` schema 6), seta esquerda apagada e direita ativa; clicar na seta direita (base do canal 6) trocou para `Ch 7`..`Ch 12` (badges 7..12 com as cores 6..11) com status `Channels 7-12`, seta esquerda ativa e direita apagada; a tecla **1** nesse banco armou o REC do `Ch 7`; a seta de posição direita do `Ch 7` trocou os canais inteiros (`[Ch 1..Ch 6, Ch 8, Ch 7, Ch 9..Ch 12]` no `.rec` e na tela); o painel **AMP** mostrou CH 1..CH 12 sem corte e selecionar **CH 12** exibiu `CHANNEL 12`. Em cópia de projeto legado schema 5 de 6 pistas (`Bank12ExportTest`, `StemExportTest` + `Pista 7.wav` copiada): carregou com `Ch 7`..`Ch 12` padrão e o áudio da pista 7 no waveform/banco 2; **EXPORT STEMS** gerou 12 WAVs 24-bit estéreo 44,1 kHz (`Pista 1 - Guitar.wav` .. `Pista 12 - Ch 12.wav`), todos com **88.200 frames**, `Pista 7 - Ch 7.wav` com pico 2097152 (0,25) e SHA-256 igual ao WAV cru copiado, as outras pistas vazias com silêncio, status `Stems exported: 12 WAVs`; **EXPORT MIX** gerou `Bank12ExportTest (mix).wav` 88.200 frames com pico 7596070; ao fechar o `.rec` foi salvo em schema 6 com 12 pistas e `Ch 7` duração 2.0 s. `--clips-selftest` passou (`OVERALL: OK`) incluindo a nova seção `[12 channels]` (numTracks=12/banks=2, padrões de nomes/arquivos/cores e migração de JSON schema 5 de 6 pistas); `--amp-selftest`, `--tuner-selftest`, `--drums-selftest` e `--sampled-selftest` também passaram (`OVERALL: OK`). README (título, mesa de mixagem, setas de banco, teclado, AMP, projeto/.rec, stems, interface, autotestes, exemplo JSON e tabela de arquivos) atualizado.

- **Setas de banco mais acima - ao vivo**: `Stage::resized` passou a posicionar os dois `ChannelBankButton` dentro da base do canal, logo acima da borda inferior do strip (`stripBounds(0).getBottom() - 16 - 8 = 918`, ocupando y lógico 918..934) em vez da faixa entre o canal e o waveform (antes y 938..954). No build Release ao vivo (`Bank12NewTest`): as setas apareceram dentro do painel inferior do primeiro e do último canal, abaixo dos faders e acima da borda do painel/waveform, sem cobrir o waveform; clicar na seta direita na nova posição (centro lógico y=926) continuou trocando para o banco `Ch 7`..`Ch 12` com status `Channels 7-12`. `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). README (mesa de mixagem, tabela de arquivos e este log) atualizado.

- **Ajuste fino das setas de banco um pouco para baixo - ao vivo**: `Stage::resized` alterou o offset vertical dos `ChannelBankButton` de `- 8` para `- 4` px lógicos em relação à borda inferior do canal, movendo as setas 4 px lógicos para baixo (de y lógico 918..934 para **922..938**, centro 930). No build Release ao vivo (`Bank12NewTest`): as setas ficaram um pouco mais baixas dentro da base do primeiro e do último canal, ainda acima da borda inferior do painel e sem tocar o waveform. `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). README (tabela de arquivos e este log) atualizado.

- **Racks pos-amp minimalistas azul/lilás e sem vão depois do amp - ao vivo**: no `AmpPanel`, o título `POST-AMP FX` subiu para y=654 (logo abaixo do cabeçote, cujo corpo termina em y=644) e os dois racks foram redesenhados como cartões minimalistas: **CHORUS** em azul (`theme::colours::blue`, `#5b8cff`) em y=676..832 e **DELAY** em lilás (`#c39bff`) em y=844..1000 (altura 156, células de knob 68 px, knobs em y+69), cada um com fundo levemente tingido, contorno fino, ponto e título na cor do efeito, sem os textos de rodapé (`AFTER AMP...`/`BYPASSED...`), e botões ON/OFF com o accent correspondente; os knobs dos racks passaram a usar o accent do próprio efeito no `refreshThemeColours` (o cabeçote continua com knobs creme). No build Release ao vivo em `Bank12NewTest`: o painel AMP abriu com o vão grande entre o gabinete e o POST-AMP FX eliminado (título e racks imediatamente após o cabeçote, sem sobreposição nem corte), CHORUS azul e DELAY lilás visíveis nos cartões/títulos/bordas/ponteiros, 3 e 4 knobs centralizados e rodapé preservado; clicar em **ON** do CHORUS trocou para `OFF` apagando título/ponto/contorno do cartão azul e o segundo clique religou (`ampChorusOn=true` no `.rec`); `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). README (seção do painel AMP, efeitos pós-amp, tabela de arquivos e este log) atualizado.

- **Amp na mesma largura dos racks e sem sombra embaixo - ao vivo**: no vetor do `AmpPanel::paint`, o cabeçote passou de `x=24, w=393` (24..417) para `x=34, w=373` (34..407), exatamente o mesmo `left=34`/`contentWidth=373` dos cartões CHORUS e DELAY; o grille foi ajustado para `x=52, w=337` (52..389), a face de controle para `x=46, w=349` (46..395) e os seis knobs do cabeçote para células de 58 px começando em x=46,5 (46,5..394,5), mantendo o centro em 220,5; a sombra preta deslocada 4 px para baixo (`fillRoundedRectangle(head.translated(0,4))`) foi removida. No build Release ao vivo (`Bank12NewTest`): o painel AMP abriu com o cabeçote alinhado exatamente às bordas esquerda/direita dos racks azul e lilás, sem sombra sob o gabinete, com grille, logo, knobs e modelo sem corte ou sobreposição; `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). README (painel AMP, tabela de arquivos e este log) atualizado.


- **Delay sincronizado ao metrônomo (SYNC) - autotestes e ao vivo**: `TrackSettings`/`TrackParameters` ganharam `ampDelaySync` (padrão false) e `ampDelayDivision` (0..7, padrão 3 = 1/8), persistidos no `.rec` (**schema 7**, campos opcionais; projetos antigos caem em false/3) e incluídos no undo/redo. Em `MixSettings.h` foram definidas as 8 divisões (`1/16`, `1/8T`, `1/16D`, `1/8`, `1/4T`, `1/8D`, `1/4`, `1/2`) e `delaySyncTimeMsFor(division, bpm) = 60000/BPM * beats`. Com sync ligado, `AmpPostFx::process` ignora `ampDelayTime` (preservado para o modo livre), usa o tempo sincronizado **igual em L e R** (sem o +60 ms do modo livre) e suaviza a transição; `ampPostFxSettingsFor(s, metronomeBpm)` recebe o BPM vivo do callback (`AudioEngine`) e do `MixdownExporter::begin` (novo parâmetro de BPM vindo do `MainComponent`), então mudar o BPM atualiza o delay em tempo real e no export. No `AmpPanel`, o rack DELAY ganhou o botão **SYNC** (58x22, lilás quando ativo) à esquerda de ON/OFF; com SYNC aceso o knob TIME vira seletor de divisão com snap (double-click volta para 1/8), o tempo livre fica guardado e o rodapé do rack mostra `SYNC <divisão> - <ms> MS` (atualizado ao arrastar o knob e ao mudar o BPM; `metronomeBpmChanged` repinta o painel). `--amp-selftest` passou (`OVERALL: OK`) com novos checks: `delay SYNC locks 1/8 to 250 ms L/R at 120 BPM` (250 ms L/R=0,288/0,288, 310 ms R=0,0000), `delay SYNC quarter at 120 BPM = 500 ms and 1/8 at 60 BPM = 500 ms` (L/R=0,288/0,288 nos dois casos) e o helper de mapeamento (1/8@120=250,00; 1/4@120=500,00; 1/8@60=500,00); `--clips-selftest` passou (`OVERALL: OK`) com a nova seção `[Delay sync settings]` (defaults, round-trip JSON, clamp 99→7, legado schema 5→false/3 e mapa BPM->ms). No build Release ao vivo em `Bank12NewTest`: o painel AMP mostrou o botão SYNC neutro ao lado do ON/OFF; clicar em SYNC o acendeu em lilás, exibiu `SYNC 1/8 - 250 MS` e gravou `ampDelaySync=true`, `ampDelayDivision=3` mantendo `ampDelayTime=0,238095`; arrastar o knob TIME trocou a divisão (3↔4) e o texto acompanhou (`SYNC 1/4T - 333 MS` reapareceu ao reabrir o projeto com a divisão 4 salva; arrastar para baixo voltou `SYNC 1/8 - 250 MS`); clicar no **+** do BPM (120→121) mudou o texto para `SYNC 1/8 - 248 MS` e gravou `bpm=121` no `.rec`; clicar em SYNC novamente desligou (`ampDelaySync=false`, texto de sync sumiu, `ampDelayTime=0,238095` preservado). `--tuner-selftest`, `--drums-selftest` e `--sampled-selftest` também passaram (`OVERALL: OK`). README (efeitos pós-amp, parâmetros do amp, projeto/schema 7, autotestes, exemplo JSON e tabela de arquivos) atualizado.


- **Seção CABINET/BYPASS removida e BYPASS do amp inteiro dentro do gabinete - ao vivo**: o `AmpPanel` removeu os botoes **CAB** e **BYPASS** e o rotulo **CABINET / BYPASS** da linha superior (ficou apenas **INPUT** com **IN 1**/**IN 2** em x=34/124, y=148); o `cabButton`/`ampCab` deixou de ter controle de UI, `TrackSettings::clampToRanges` forca `ampCab = true` para projetos antigos e `AudioEngine`/`Exporter` passam `cab = true` ao `AmpSim::processStereoSum` (o cabinet e sempre parte do amp). O antigo `bypassButton` virou um botao **BYPASS** 76x22 dentro do proprio gabinete, no canto inferior direito do grille (x=300..376, y=592..614), com accent coral e tooltip `Bypass the entire amp and cabinet together (raw signal, post-amp FX off)`; quando ativo o status da linha `CHANNEL n` muda para `AMP: BYPASS` e o motor/exportador pulam o amp + cabinet + racks pos-amp, mantendo o sinal cru. No build Release ao vivo em `Bank12NewTest`: o painel AMP abriu sem a secao CABINET/BYPASS e apenas com INPUT/IN1/IN2; o botao BYPASS apareceu integrado ao grille ao lado do nome do modelo, sem sobreposicao; clicar nele o acendeu em coral e gravou `ampBypass=true` no `.rec` (com `ampCab=true`), e clicar novamente desligou (`ampBypass=false`). `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). README (secao do painel AMP, DSP do gabinete, tabela de arquivos e este log) atualizado.


- **BYPASS desliga so o amp/cabinet (pos-amp FX continuam) e texto POST-AMP FX removido - ao vivo**: no `AudioEngine` o modo `ampBypass` agora reseta/apenas pula o `ampSims` (amp + cabinet) e sempre executa `ampPostFx.process(...)` com o sinal resultante; no `MixdownExporter`, pistas AMP sempre passam por `ampPostFx` e o `AmpSim` so roda quando `! ampBypass`, entao CHORUS e DELAY continuam ativos mesmo com o amp bypassado. O tooltip do botao passou a `Bypass the amp and cabinet only (post-amp chorus/delay keep processing)`. No `AmpPanel::paint` o texto `POST-AMP FX` foi removido e os racks subiram/esticaram para ocupar o espaco sem vao: CHORUS em y=654..820 e DELAY em y=832..998 (altura 166, knobs em y+74), mantendo o rodape. No build Release ao vivo em `Bank12NewTest`: o painel AMP abriu sem nenhum texto `POST-AMP FX`, com o cartao CHORUS azul imediatamente abaixo do gabinete (sem vao vazio) e o DELAY lilas logo em seguida, sem sobreposicao/corte. Para validar o audio, uma copia `BypassFxTest` de `Bank12ExportTest` (canal 1 com `inputSource=11`, `ampModel=CRUNCH`, CHORUS/DELAY ON) exportou mixes de 88.200 frames: com bypass OFF o mix saiu com pico 7.596.070 e SHA-256 `1d717ac891a745d6...`; com **BYPASS ON e FX ON** o pico caiu para 4.064.875 (SHA `0513c61db9fb3f20...`) e com **BYPASS ON e FX OFF** o pico foi 3.706.385 (SHA `755961aa7d66dbf9...`) — a diferenca entre os dois ultimos mixes prova que CHORUS/DELAY continuam processando durante o bypass, enquanto o primeiro confirma que o amp/cabinet fica fora. `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). README (secao do amp, efeitos pos-amp, tabela de arquivos e este log) atualizado.


- **AMP sai do dropdown e vira insert por canal ativado no painel lateral (qualquer fonte, inclusive samples) - autotestes e ao vivo**: `inputSource` agora tem 11 opcoes (0..10; sem AMP/11), o menu `InputBadge` perdeu o grupo **AMPS** e `TrackSettings`/`TrackParameters`/`.rec` (**schema 8**) ganharam `ampInsert` (padrão false). O `AmpPanel` ganhou o botão **AMP OFF/AMP ON** (112x30, x=226..338, y=148) ao lado de **IN 1**/**IN 2**; ele liga/desliga o insert inteiro no canal selecionado, funciona com qualquer fonte (hardware, `PIANO`, `S.PIANO`, `S.BASS`, bateria) e a linha de status mostra `AMP OFF`, `AMP: <modelo>` ou `AMP: BYPASS`. No motor (`AudioEngine`/`Exporter`/`MixProcessor`), o processamento do `AmpSim` + `AmpPostFx` passou a depender de `s.ampInsert` em vez de `inputSource==11`; `BYPASS` continua desligando só amp+cabinet e os racks pós-amp seguem processando, e `AMP OFF` deixa o sinal cru. A captura/execução dos instrumentos já existentes (PIANO/S.PIANO/S.BASS/drums) foi mantida e agora pode receber o insert. Projetos antigos com `inputSource` 11..14 são migrados no load para `ampInsert=true` e `inputSource=ampInput` (IN1/IN2), preservando o `ampModel`; o `--clips-selftest` passou (`OVERALL: OK`) com a nova seção `[Amp insert]` (default false, round-trip com `inputSource=4` S.PIANO, migração schema 7 `inputSource=11/ampInput=1/ampModel=2` → `ampInsert=true/inputSource=1/ampModel=2` e schema 4 `inputSource=13` → `ampInsert=true/inputSource=0/ampModel=2`). No build Release ao vivo em `Bank12NewTest`: o dropdown do canal mostrou apenas **INPUTS / INSTRUMENTS / DRUMS** (sem AMPS/AMP); o painel AMP exibiu o botão `AMP OFF` ao lado de IN1/IN2, clicar virou `AMP ON` (verde) e a linha `AMP: CLEAN`, gravando `schema 8`, `ampInsert=true`, `inputSource=0` no `.rec`; trocar a fonte do canal para **PIANO** com o painel aberto manteve o insert ligado (`inputSource=3`, `ampInsert=true`) e o painel não fechou. Em projeto temporário `AmpSampleTest` (canal 1 com fonte **S.PIANO** `inputSource=4` e `Pista 1.wav`), o export de mix com `ampInsert=true` (CRUNCH, gain 0.8, chorus/delay ON) deu 88.200 frames, pico 4.911.590 e SHA `ec9a30e0acf913bd...`, contra pico 7.060.938 e SHA `0379cce9933f2174...` com `ampInsert=false` — confirmando o insert funcionando em canal de instrumento sampleado. `--amp-selftest`, `--tuner-selftest`, `--drums-selftest` e `--sampled-selftest` também passaram (`OVERALL: OK`). README (mesa de mixagem, seção do insert AMP, painel AMP, projeto/schema 8, guia de uso, exemplo JSON e tabela de arquivos) atualizado.


- **Painel renomeado para HACK e tuner simetrico com a nota no meio - ao vivo**: o titulo do painel lateral passou de `AMP SIMULATOR` para **`HACK`**, o botao da barra superior de `AMP` para **`HACK`** (tooltip `Open the Hack panel for the selected channel`) e o item do menu de contexto da pista para **`Hack panel`**. O cartao `AmpTunerDisplay` cresceu para 385x128 (x=28..413, y=258..386) e foi redesenhado de forma simetrica: `TUNER` a esquerda e `IN 1`/`IN 2` a direita no topo, a nota grande (`30 px`) centralizada horizontalmente no meio do cartao (rect y=28..66), o status (`IN TUNE`/cents/`LISTENING`/`NO SIGNAL`) centralizado logo abaixo (y=66..81), o medidor -50..+50 com margens iguais de 24 px (barra em y=95, ticks e rotulos `-50`/`-25`/`0`/`+25`/`+50` simetricos, agulha central de 25 px em y=82..107) e o `ampInput` IN1/IN2 continua escolhendo a entrada fisica monitorada. No build Release ao vivo em `Bank12NewTest`: a barra superior mostrou o botao **HACK**, o painel abriu com o titulo **HACK** e o tuner apareceu centralizado (`--` no meio, `NO SIGNAL` abaixo, medidor e rotulos simetricos com a agulha no centro), sem sobreposicoes com os botoes de modelo acima nem com o cabecote/knobs abaixo. `--tuner-selftest`, `--amp-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). README (painel HACK, tuner simetrico, tabela de arquivos e este log) atualizado.

- **Container do tuner na mesma largura dos outros elementos - ao vivo**: `AmpPanel::resized` mudou o `AmpTunerDisplay` de `sidePadding`/385 px (`x=28..413`) para **`x=34, width=373`** (`x=34..407`), exatamente o mesmo `left=34`/`contentWidth=373` do bloco INPUT, botões de modelo, cabeçote do amp, racks CHORUS/DELAY e rodapé (altura 128 e y=258..386 mantidos; o layout interno simétrico com a nota centralizada e o medidor de margens iguais continua dentro dos 373 px). No build Release ao vivo em `Bank12NewTest`: o cartão TUNER apareceu alinhado às mesmas bordas esquerda/direita do botão AMP ON, dos knobs do cabeçote e dos racks azul/lilás, sem corte de `-50`/`+50` nem sobreposição. `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). README (seção do tuner, tabela de arquivos e este log) atualizado.


- **Linha INPUT dividida ao meio e botao HACK OFF/ON expandido na metade direita - ao vivo**: em `AmpPanel::resized` a linha de y=148 (largura 373 px, x=34..407) foi dividida em duas metades iguais de 182 px com 9 px de vao: a metade esquerda contem **IN 1** e **IN 2** (88x30 cada, 6 px entre eles; x=34..122 e x=128..216) e a metade direita e totalmente ocupada pelo botao de ativacao do hack **HACK OFF/HACK ON** (182x30, x=225..407), antes limitado a 112 px. O rotulo e o status passaram a usar o nome HACK: `HACK OFF` quando o insert esta desligado, `HACK ON` aceso quando ligado e a linha de status `HACK: <modelo>` / `HACK: BYPASS` / `HACK OFF` (tooltip `Enable/disable the Hack amp insert...`). No build Release ao vivo em `Bank12NewTest`: a linha apareceu simetrica, com IN1/IN2 ocupando exatamente a metade esquerda e HACK ON preenchendo a metade direita; clicar em HACK ON desligou para `HACK OFF` (neutro) com status `HACK OFF` e gravou `ampInsert=false` no `.rec`, e o botao ocupa toda a metade direita sem sobreposicao. `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). README (secoes do insert AMP, painel HACK, guia de uso, tabela de arquivos e este log) atualizado.


- **Seletor de input removido do painel HACK e botao HACK OFF/ON em largura total - ao vivo**: o `AmpPanel` removeu os botoes **IN 1**/**IN 2**, o rotulo **INPUT** e os callbacks `in1Button`/`in2Button` (a fonte ja e escolhida no dropdown do canal); o campo `ampInput` continua persistido e o afinador segue monitorando a entrada salva (padrao IN1; mostra `IN 1`/`IN 2` no cabecalho do TUNER). O botao de ativacao do insert **HACK OFF/HACK ON** passou a ocupar toda a largura da linha de 373 px (x=34..407, y=148, h=30) no lugar da metade direita de 182 px. No build Release ao vivo em `Bank12NewTest`: o painel abriu sem o bloco INPUT/IN1/IN2 e com o botao **HACK OFF** centralizado de ponta a ponta na mesma largura do cabecote/racks/afinador, seguido pela linha `CHANNEL 1` / `HACK OFF` e pelos modelos CLEAN/CRUNCH/LEAD/BASS, sem sobreposicoes. `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). README (secoes do insert AMP, painel HACK, afinador, tabela de arquivos e este log) atualizado.

- **Abas de canal do HACK em 2 linhas de 6 - ao vivo**: `AmpPanel::resized` trocou a fileira unica de 12 abas por duas linhas de 6 botoes de 60x24 px com 5 px entre colunas (x=28..413, preenchendo exatamente os 385 px): CH 1..CH 6 na primeira linha (y=84..108) e CH 7..CH 12 na segunda (y=111..135, gap vertical de 3 px), mantendo o botao **HACK OFF/HACK ON** em y=148 sem sobreposicao (13 px de respiro) e todo o restante do painel nas mesmas posicoes. No build Release ao vivo em `Bank12NewTest`: as duas fileiras de abas apareceram centralizadas e legiveis (CH 1 destacado como ativo), com CH 1..6 em cima e CH 7..12 embaixo, sem tocar o botao HACK OFF; `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). README (secao do painel HACK, tabela de arquivos e este log) atualizado.

- **Setas ↑/↓ ajustam o MONITOR OUT - build e autotestes**: `MainComponent::keyPressed`/`keyStateChanged` passaram a tratar `upKey`/`downKey` com guardas `upKeyHeld`/`downKeyHeld` (um passo por toque; soltar libera em `keyStateChanged` e `releaseAllHeldInputs`): cada toque chama `adjustMonitorOut(±0,05)` que converte o valor atual via `monitorOutKnobForParam`, soma/subtrai 5% do knob com clamp 0..1, grava `monitorOutParamForKnob` em `parameters.masterMonitorOut`, sincroniza o `MasterStrip` (knob grande MONITOR OUT), persiste em `%APPDATA%\TR-256\monitor-out.txt` via `monitorOutChanged()` e mostra `Monitor out: N%` no status. As setas ←/→ de REW/FFW não foram alteradas e não entram em undo/redo nem no `.rec`. Build Release OK e `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`); o teste ao vivo de teclado não foi executado para não sobrescrever a preferência global `monitor-out.txt` do usuário em `%APPDATA%\TR-256`. README (MONITOR OUT e lista de atalhos) atualizado.

- **Templates de projeto no painel PROJECT - autotestes e ao vivo**: adicionado `ProjectState::asTemplate(nome)` para gerar um template a partir do estado atual: mantém a configuração dos 12 canais (nomes, fontes, cores, EQ/HPF/compressor, faders, pans, mute/solo, `ampInsert`/HACK, modelo/knobs/cabinet/bypass, chorus/delay/sync), master, reverb, metrônomo e BPM; limpa clipes, camadas, durações, trim, letras/notas, zera o arquivo base para `Pista 1.wav`..`Pista 12.wav` e deixa `armed=false`/`hasClipsData=true`. No `ProjectsPanel`, a lista de projetos termina em y=768 e ganhou a seção **TEMPLATES** (divisor em y=780, contador `N TEMPLATES`, combo `Empty Project` + `<pasta-base>/Templates/*.rectpl` em y=816..844, campo de nome + **SAVE** em y=852..880, dica em y=886, **DELETE** habilitado só com template salvo). `MainComponent::saveCurrentAsTemplate` usa `captureHistoryState().asTemplate(nome)` e grava o JSON `TR256Project` schema 8 no `.rectpl` (mesmo nome sobrescreve; nome vazio recusa com `Type a template name first`); `createNewProject(nome, templateFile)` carrega o `.rectpl`, aplica `asTemplate`, grava o `.rec` inicial na pasta nova e chama o `loadProject` normal; `deleteTemplateRequested` confirma e move o `.rectpl` para `<pasta-base>/Backups`. Autoteste: `--clips-selftest` passou (`OVERALL: OK`) com a nova seção `[Project templates]` (`asTemplate` mantém canal/master/reverb/BPM, limpa áudio/clipes/camadas/durações/trim/letras/armed e faz round-trip JSON); `--amp-selftest`, `--tuner-selftest`, `--drums-selftest` e `--sampled-selftest` também passaram (`OVERALL: OK`). Teste ao vivo no build Release com projeto temporário `TemplateSourceTest` (pasta-base temporária `tr256-undo-test`, sem tocar em `Documentos/TR-256`, `%APPDATA%\TR-256` nem `Samples/`): no painel PROJECT, a seção TEMPLATES apareceu com `Empty Project` e `DELETE` desabilitado; digitei `Band Template` e cliquei **SAVE** — foi criado `tr256-undo-test/Templates/Band Template.rectpl` com `name=Band Template`, track1 `Lead Guitar`/`Pista 1.wav`/`inputSource=4` S.PIANO/`ampInsert=true`/`ampModel=2` CRUNCH/`ampBypass=true`/`channelColour=9`/`fader=0.42`, track2 `Bass`, `master.fader=0.33`, `reverb.time=0.72`, `bpm=144`, `trimStart/End=0`, `clips=[]`, `layers=[]`, `durationSeconds=0` e `lyrics=""`; o combo passou a mostrar `Band Template`, `DELETE` ficou ativo e o status mostrou `Template saved: Band Template`. Em seguida digitei `FromBandTemplate` no campo NEW PROJECT e cliquei **NEW PROJECT**: a pasta `FromBandTemplate` foi criada com `FromBandTemplate.rec` contendo o setup do template (`Lead Guitar`/`Pista 1.wav`/S.PIANO/HACK CRUNCH+bypass/cor 9/fader 0.42, `Bass`, master 0.33, reverb 0.72, BPM 144), `clips=[]`/`layers=[]`/`durationSeconds=0`, `trim=0`, `lyrics=""` e sem nenhum WAV copiado; o projeto abriu como **OPEN** e o status mostrou `Project created from template: Band Template`. Por fim, cliquei **DELETE** no template selecionado, confirmei no diálogo `Delete template` e o arquivo foi movido para `tr256-undo-test/Backups/Band Template 2026-12-27 17-33-44.rectpl`; o combo voltou a `Empty Project`, o contador ficou `0 TEMPLATES`, `DELETE` voltou a ficar desabilitado e o status mostrou `Template moved to Backups: Band Template`. README (projeto/arquivos, painel PROJECT, autotestes, tabela de arquivos e este log) atualizado.

- **Atalhos `[`/`]` para IN/OUT e `,`/`.` para PUNCH IN/PUNCH OUT - build, autotestes e ao vivo**: `MainComponent::keyPressed` passou a tratar os caracteres `[`, `]`, `,` e `.` (permitindo AltGr/Ctrl+Alt para layouts que digitem colchetes com AltGr e ignorando texto em edição via `isEditingText`) com debounce próprio (`inKeyHeld`, `outKeyHeld`, `punchInKeyHeld`, `punchOutKeyHeld`; soltura detectada em `keyStateChanged` com `KeyPress::isKeyCurrentlyDown` e limpa em `releaseAllHeldInputs`): `[`/`]` chamam `setTrimInAtPlayhead`/`setTrimOutAtPlayhead` (primeiro toque marca IN/OUT no playhead, segundo limpa o marcador preservando o outro, com as mesmas validações de áudio/mínimo 20 ms/bloqueio durante gravação-exportação-salvamento e fora do undo/redo) e `,`/`.` chamam `togglePunchIn`/`togglePunchOut` (mesmo toggle dos botões PUNCH IN/PUNCH OUT, com validações de ordem e áudio). Build Release OK e `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). No teste ao vivo em projeto temporário `KeysMarkersTest` (cópia de `AmpSampleTest` com 2 WAVs, pasta-base temporária `tr256-undo-test`, sem tocar em `Documentos/TR-256`, `%APPDATA%\TR-256` nem `Samples/`), com o playhead posicionado em 00:00.87 pela waveform: `]` ativou OUT (`trimEnd=0.8701` no `.rec`, botão OUT aceso, status `OUT set at 00:00.87`) e `]` novamente limpou (`trimEnd=0` no `.rec`, status `OUT cleared`, marcador some); `[` ativou IN (`trimStart=0.8701` no `.rec`, botão IN aceso, status `IN set at 00:00.87`, trecho anterior escurecido) e `[` novamente limpou (`trimStart=0`, status `IN cleared`); `,` armou PUNCH IN (rótulo/marcador PUNCH IN e botão aceso, status `Punch-in set at 00:00.87`) e `,` novamente desligou (`Punch-in off`); `.` armou PUNCH OUT (rótulo/marcador PUNCH OUT e botão aceso, status `Punch-out set at 00:00.87`) e `.` novamente desligou (`Punch-out off`). README (seções IN/OUT, PUNCH-IN/PUNCH-OUT, atalhos de teclado e este log) atualizado.

- **HACK mais compacto: modelo fora do grille, cabecote e racks CHORUS/DELAY mais baixos - build, autotestes e ao vivo**: no `AmpPanel`, o nome do modelo deixou de ser desenhado dentro do grille (o seletor CLEAN/CRUNCH/LEAD/BASS acima do tuner e a linha de status `HACK: modelo` continuam); o cabecote vetorial passou de 254 px para **204 px** de altura (y=390..594), o grille de 132 px para **92 px** (y=488..580), o selo `TR-256` ficou em 116x32 no topo do grille (y=498..530) e o botao **BYPASS** 76x22 foi reposicionado para x=300..376, y=546..568 (canto inferior direito do grille, 12 px da borda). Os racks pos-amp tambem encolheram: **CHORUS** azul passou para y=604..744 e **DELAY** lilas para y=756..896, ambos com **140 px** de altura (antes 166 px), celulas de knob de 68 px e offset vertical do knob reduzido de 74 para **50 px** (mantendo o texto `SYNC <div> - <ms> MS` no rodape do DELAY); o rodape do painel permaneceu em y=1040. Build Release OK e `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). No build Release ao vivo em projeto temporario `KeysMarkersTest` (pasta-base temporaria `tr256-undo-test`, sem tocar em `Documentos/TR-256`, `%APPDATA%\TR-256` nem `Samples/`): o painel HACK abriu com o cabecote mais baixo e sem nenhum nome de modelo dentro do grille (apenas `TR-256` e `BYPASS`), com os botoes/knobs do cabecote sem sobreposicao, e com os cartoes CHORUS e DELAY mais baixos e compactos, sem cortes; clicar no **BYPASS** na nova posicao (x=300..376/y=546..568) acendeu o botao em coral e gravou `ampBypass=true` no `.rec`; clicar no **SYNC** do DELAY na nova posicao gravou `ampDelaySync=true`/`ampDelayDivision=3` e exibiu `SYNC 1/8 - 250 MS` no rodape do rack sem sobreposicao com os knobs. README (secao do painel HACK, efeitos pos-amp, tabela de arquivos e este log) atualizado.

- **Barra superior com todos os botoes de comando em icones (teste visual e funcional) - build, autotestes e ao vivo**: `ToolbarButton::Icon` ganhou `metronome`, `monitor`, `hack`, `lyrics`, `project` e `exportMix` (este ultimo para evitar a palavra reservada `export`), e `Toolbar.cpp` desenha glifos vetoriais 18x18 no mesmo estilo cinza escuro dos icones existentes: metronomo inclinado com peso, fones de ouvido (MONITOR), raio (HACK), documento com linhas (LYRICS), pasta (PROJECT), caixa com seta para cima (EXPORT), alem da engrenagem (SETTINGS) e setas curvas (UNDO/REDO). Os botoes METRONOME, MONITOR, HACK, LYRICS, PROJECT e EXPORT deixaram de ser pilulas de texto e passaram a usar `getPreferredWidth() = 32 px` (mesmo tamanho dos botoes-icone existentes), mantendo os estados aceso/aceso por painel, hover/pressionado em cinza e os callbacks; tooltips foram adicionados para METRONOME (`Toggle the metronome on/off (C)`), MONITOR (`Toggle input monitoring for armed tracks`) e PROJECT (`Open the project library panel`). O EXPORT ganhou uma barra de progresso fina sob o icone (`ToolbarButton::setProgress`/`setExportState`) e o tooltip muda para `Exporting N%` durante a exportacao. Build Release OK e `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). No teste ao vivo em projeto temporario `KeysMarkersTest` (pasta-base temporaria `tr256-undo-test`, sem tocar em `Documentos/TR-256`, `%APPDATA%\TR-256` nem `Samples/`): a barra superior apareceu sem nenhum texto de botao, apenas com os icones de metronomo, undo/redo, fones, raio, documento, pasta, exportacao e engrenagem, todos legiveis e sem sobreposicao (o espaco livre para o nome/status do projeto aumentou); clicar no icone de pasta abriu o painel PROJECTS, o de documento abriu LYRICS & NOTES, o de raio abriu HACK, o de caixa/seta abriu EXPORT e a engrenagem abriu SETTINGS, e um segundo clique em cada um fechou o painel correspondente; o icone de fones desligou a monitoracao (status `Input monitoring off (recording and playback continue)`) e religou; o icone de metronomo alternou o estado (status `Metronome on (plays in PLAY/REC)`/`Metronome off`). A barra de progresso do EXPORT nao foi exercitada ao vivo (exportacao rapida demais para captura), mas o caminho de estado/tooltip foi compilado. README (interface, estilo da barra superior, tabela de arquivos e este log) atualizado.

- **Destaque azul pouco saturado nos icones ativos de MONITOR e METRONOME - build, autotestes e ao vivo**: `ToolbarButton` ganhou `setToggledAccentColour` (opcional por botao) e o `Toolbar` passou a aplica-lo apenas em `monitorButton` e `metronomeButton`; quando `toggled` e com accent, o botao usa icone e contorno em azul pouco saturado **`#4f789b`** e preenchimento azul-acinzentado bem claro **`#e8eef3`** (hover **`#f0f4f8`**), enquanto os demais botoes-icone de painel (PROJECT/LYRICS/HACK/EXPORT/SETTINGS) continuam com o destaque neutro em cinza (`#ededed`/`#3f3f3f`) e os botoes desligados permanecem cinza escuro sobre `#dedede`. Build Release OK e `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). No teste ao vivo em projeto temporario `KeysMarkersTest` (pasta-base temporaria `tr256-undo-test`, sem tocar em `Documentos/TR-256`, `%APPDATA%\TR-256` nem `Samples/`): com MONITOR ligado (padrao) o icone de fones ficou azul `#4f789b` com contorno azul e fundo levemente azulado enquanto o METRONOMO desligado permaneceu cinza escuro; clicar no METRONOMO ligou-o e ambos ficaram azuis (status `Metronome on (plays in PLAY/REC)`); clicar no MONITOR desligou-o e somente os fones voltaram ao cinza escuro, mantendo o metronomo azul (status `Input monitoring off...`); religar o MONITOR restaurou os dois azuis. README (interface, estilo da barra superior, tabela de arquivos e este log) atualizado.

- **Destaque azul de MONITOR/METRONOME movido para o preenchimento - build, autotestes e ao vivo**: apos o teste anterior, o accent de `monitorButton`/`metronomeButton` ligados deixou de colorir icone/contorno/borda e passou a preencher o botao com o azul pouco saturado **`#4f789b`** (hover **`#5b84a6`**, pressionado **`#436987`**), mantendo o icone claro **`#f1f5f8`** e o contorno cinza escuro neutro **`#3f3f3f`** igual ao dos outros botoes ligados (sem azul no contorno); desligados continuam cinza escuro sobre `#dedede` e os demais botoes-icone de painel seguem sem accent. Build Release OK e `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). No teste ao vivo em `KeysMarkersTest` (pasta temporaria `tr256-undo-test`, sem tocar em `Documentos/TR-256`, `%APPDATA%\TR-256` nem `Samples/`): com MONITOR e METRONOMO ligados os dois botoes apareceram preenchidos de azul `#4f789b` com fones e metronomo em cinza muito claro e contorno cinza escuro, sem borda azul, enquanto os demais icones permaneceram claros com glifos cinza escuro. README (interface, estilo da barra superior, tabela de arquivos e este log) atualizado.

- **Destaque azul do preenchimento aplicado tambem aos icones dos paineis laterais - build, autotestes e ao vivo**: o `Toolbar` passou a chamar `setToggledAccentColour(toolbarStyle::toggledAccent)` tambem em `projectButton`, `lyricsButton`, `ampButton`, `exportButton` e `settingsButton` (antes so `monitorButton`/`metronomeButton` tinham o accent), entao todos os botoes de comando com estado ligado/desligado usam o mesmo preenchimento azul pouco saturado **`#4f789b`** (hover `#5b84a6`, pressionado `#436987`) com icone claro **`#f1f5f8`** e contorno cinza escuro neutro **`#3f3f3f`** (sem azul no contorno) quando abertos/ligados, e voltam ao fundo claro cinza com glifo cinza escuro quando fechados/desligados. Build Release OK e `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). No teste ao vivo em `KeysMarkersTest` (pasta temporaria `tr256-undo-test`, sem tocar em `Documentos/TR-256`, `%APPDATA%\TR-256` nem `Samples/`): abrir cada painel pelo icone correspondeu ao preenchimento azul no proprio icone — PROJECT (pasta), LYRICS (documento), HACK (raio), EXPORT (caixa/seta) e SETTINGS (engrenagem) — mantendo MONITOR e METRONOMO tambem azuis; fechar cada painel devolveu o icone ao fundo claro com glifo escuro. README (interface, estilo da barra superior, tabela de arquivos e este log) atualizado.

- **MONITOR ao lado do METRONOME e separador discreto antes dos paineis - build, autotestes e ao vivo**: em `Toolbar::resized`, `monitorButton` saiu do grupo direito e passou para o inicio do bloco do metronomo, imediatamente a esquerda de `metronomeButton` (ordem esquerda->direita: `MONITOR` 32 px, 6 px de vao, `METRONOME` 32 px, 4 px, knob de volume 30 px, 6 px, LEDs de tempo 39 px, 8 px, pilula BPM 128 px, 14 px, `UNDO`, 8 px, `REDO`); os icones de painel ficam a direita de UNDO/REDO (`HACK`, `LYRICS`, `PROJECT`, `EXPORT`, `SETTINGS`) com um vao total de 16 px entre REDO e HACK e um separador vertical de **1 px** desenhado em `Toolbar::paint` (`panelSeparatorX`, y=7..28, cinza claro/escuro do tema com 22% de alfa) no centro desse vao. Build Release OK e `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). No teste ao vivo em `KeysMarkersTest` (pasta temporaria `tr256-undo-test`, sem tocar em `Documentos/TR-256`, `%APPDATA%\TR-256` nem `Samples/`): a barra superior mostrou os fones (`MONITOR`, azul quando ligado) imediatamente ao lado do metronomo (azul quando ligado), seguido do knob/pontos/BPM, UNDO/REDO, o separador vertical fino e discreto, e os cinco icones de painel; clicar no icone de fones na nova posicao desligou/religou a monitoracao (fundo azul -> claro e status `Input monitoring off...`) e clicar na pasta PROJECT abriu o painel mantendo o layout e o separador. README (interface, estilo da barra superior, tabela de arquivos e este log) atualizado.

- **Atalho M para MONITOR e reverificacao de , / . para PUNCH IN/PUNCH OUT - build, autotestes e ao vivo**: `MainComponent::keyPressed` passou a tratar a tecla `m`/`M` (sem Ctrl/Alt e ignorada quando `isEditingText`) com `mKeyHeld` para debounce: o primeiro toque chama `monitorToggled()`, o mesmo caminho do botao de fones da barra (inverte `engine.outputMonitoringEnabled`, atualiza o icone azul/cinza e o status `Input monitoring on`/`Input monitoring off (recording and playback continue)`), e a soltura e detectada em `keyStateChanged` via `KeyPress::isKeyCurrentlyDown('M')` e limpa em `releaseAllHeldInputs`. Os atalhos `,` e `.` para PUNCH IN/PUNCH OUT (com `punchInKeyHeld`/`punchOutKeyHeld`) ja estavam presentes desde o commit anterior e foram reverificados no build atual. Build Release OK e `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). No teste ao vivo em `KeysMarkersTest` (pasta temporaria `tr256-undo-test`, sem tocar em `Documentos/TR-256`, `%APPDATA%\TR-256` nem `Samples/`): `M` desligou a monitoracao (icone de fones voltou ao cinza claro, status `Input monitoring off (recording and playback continue)`) e `M` novamente religou (icone azul, status `Input monitoring on`); com o playhead em 00:00.87, `,` armou PUNCH IN (marcador e botao PUNCH IN acesos, status `Punch-in set at 00:00.87`), `,` novamente desligou (`Punch-in off`), `.` armou PUNCH OUT (marcador e botao PUNCH OUT acesos, status `Punch-out set at 00:00.87`) e `.` novamente desligou (`Punch-out off`). README (MONITOR, lista de atalhos e este log) atualizado.

- **Clip gain por Ctrl + mouse sobre o clipe - autotestes e ao vivo**: `TrackClip` ganhou `gainDb` (0 dB = unidade, clamp **-24..+24 dB**, helpers `clampClipGainDb`/`clipGainLinearForDb`/`clipGainNormalised`/`clipGainDbText` em `Clip.h`); o `.rec` subiu para **schema 9** com `clips[].gainDb` opcional (projetos schema 8 sem o campo carregam 0 dB; fatiar/duplicar preservam o ganho). O ganho e nao destrutivo e multiplica a leitura daquele clipe em `AudioEngine::resolveTrackBlock` (incluindo o crossfade de camadas superiores), nos picos de overview em `computeTrackPeaks`, e portanto no playback, monitoracao, exportacao de mix e stems via `readTracksBlock`; nenhum WAV e alterado. No `WaveformPanel` (modo de clipes/Solo), manter Ctrl e passar o mouse sobre um clipe mostra a linha horizontal de clip gain (creme com sombra, alca circular no centro e etiqueta `0.0 dB`/`+X.X dB`/`-X.X dB` na direita; o tooltip geral da waveform e suprimido durante o overlay); com Ctrl pressionado, arrastar verticalmente ajusta **0,5 dB/px** (**0,1 dB/px** com Shift), com snap para 0,0 dB perto do centro. Durante o arraste `onClipGainChanging` atualiza o projeto/engine ao vivo (status `Clip gain: +X.X dB`, sem passo de undo ainda), e ao soltar `onClipGainChanged` confirma (`recordHistoryStep("clip-gain")`, salva o `.rec`, status `Clip gain: +X.X dB (Track N)`); arrastar de volta ao valor inicial cancela sem criar passo. Build Release OK e `--clips-selftest` passou (`OVERALL: OK`) com a nova secao `[Clip gain]` (default 0 dB, clamp, round-trip JSON schema 9, legado schema 8 = 0 dB, preservacao em fatiar/duplicar); `--amp-selftest`, `--tuner-selftest`, `--drums-selftest` e `--sampled-selftest` tambem passaram (`OVERALL: OK`). No teste ao vivo em `KeysMarkersTest` (pasta temporaria `tr256-undo-test`, sem tocar em `Documentos/TR-256`, `%APPDATA%\TR-256` nem `Samples/`): com a pista 1 em Solo, Ctrl + mouse sobre o clipe mostrou a linha em `0.0 dB` com alca e etiqueta; Ctrl+arraste para cima alterou ao vivo para `Clip gain: +19.2 dB` e gravou `schema 9` com `gainDb=19.164398`; o botao UNDO restaurou `gainDb=0` e o REDO voltou a `19.164398`; um segundo arraste para `+7.380402 dB` foi exportado em mix: referencia com ganho 0 dB teve pico `4.911.590` e RMS `3.586.622,7` (SHA `55776ff727d69d2d...`), e com `+7,38 dB` no clipe o mix `(mix) 2.wav` teve pico `7.351.995` e RMS `4.473.085,8` (SHA `682463bcd239e413...`), confirmando o ganho aplicado no audio exportado; os WAVs `Pista 1.wav`/`Pista 7.wav` permaneceram intactos. README (edicao de clipes, projeto/schema 9, exemplo JSON, autotestes, tabela de arquivos e este log) atualizado.

- **REC durante gravacao encerra somente a gravacao e mantem o PLAY - build, autotestes e ao vivo**: novo `AudioEngine::finishRecordingKeepPlaying()` (e `toggleRecording()` passa a chama-lo quando ja esta gravando) limpa os marcadores de punch, troca `transportState` para `TransportState::playing` sem `seek`, sem `fadeRequested` e sem parar o transporte, aguarda o bloco em voo sob `structuralLock` para ler o intervalo capturado, descarta camadas novas vazias ou inicia `beginSaveOfArmedTracks()` e mantem o playhead atual; `MainComponent::handleToggleRecord` no estado recording passou a chamar `finishRecordingKeepPlaying()` + `handleRecordingFinished()` + `syncArmButtons` + status `Playing`, sem `setCounterSeconds(0)`. Com isso REC (botao, `R` ou `Espaco` durante a take) finaliza a captura e volta para PLAY do ponto atual, enquanto STOP/Esc continuam usando `engine.stop()` (para o transporte e volta a 0). Build Release OK e `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). No teste ao vivo em projeto temporario `RecKeepLong` (pasta `tr256-undo-test`, WAV de 6 s, sem tocar em `Documentos/TR-256`, `%APPDATA%\TR-256` nem `Samples/`): com a pista 1 armada, cliquei no botao REC, aguardei ~0,7 s e cliquei no REC novamente; o transporte permaneceu em PLAY (botao PLAY aceso), o status passou a `Track 1 saved`, o contador seguiu avancando de `00:00:88` para `00:02:84` e depois `00:03:86` (sem voltar a 0) e a take foi gravada como `Pista 1 camada 1.wav` com clipe `[0..1,1378 s]` em camada 1 no `.rec`. README (transporte/REC, secao de gravacao, atalhos Espaco/R, tabela de arquivos e este log) atualizado.

- **Atalhos `;` para `[--]` e `/` para GRID - build, autotestes e ao vivo**: `WaveformPanel` ganhou os metodos publicos `toggleGrid()` e `toggleTrimOnly()` compartilhados pelos botoes (`gridButton.onClick`, `trimOnlyButton.onClick`) e pelos atalhos; `toggleTrimOnly()` so ativa quando ha IN/OUT ativo (igual ao botao desabilitado) e dispara `onTrimOnlyChanged` (persistindo `%APPDATA%\TR-256\waveform-view.txt` e chamando `applyTrimRangeToEngine`), enquanto `toggleGrid()` apenas inverte `gridEnabled`/`gridButton`/repaint (sem persistencia). `MainComponent::keyPressed` passou a tratar `;` e `/` no mesmo bloco dos atalhos de marcadores (com a mesma permissao de AltGr), com debounce `trimOnlyKeyHeld`/`gridKeyHeld`; a soltura e detectada em `keyStateChanged` via `KeyPress::isKeyCurrentlyDown(';')`/`('/')` e os flags sao limpos em `releaseAllHeldInputs`; letras seguradas nao repetem o toggle e o texto em edicao continua ignorado. Build Release OK e `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). No teste ao vivo em projeto temporario `ShortcutToggleTest` (6 s, pasta `tr256-undo-test`, sem tocar em `Documentos/TR-256`/`Samples/`): com IN/OUT marcados via `[` e `]`, `;` alternou o `[--]` (zoom para o trecho IN..OUT com o botao aceso versus linha do tempo inteira com os marcadores visiveis e `[--]` apagado) e gravou/restaurou a preferencia `waveform-view.txt` a cada toggle; `/` ligou o GRID (linhas de compasso verticais e botao GRID aceso) e `/` novamente desligou; a preferencia original do usuario em `%APPDATA%\TR-256\waveform-view.txt` (`on`) foi preservada/restaurada ao final do teste. README (atalhos, IN/OUT, GRID, tabela de arquivos e este log) atualizado.

- **Takes de overdub substituem o trecho em linha unica (sem empilhar) com crossfade nao destrutivo - autotestes e ao vivo**: `ClipEditing` ganhou `splitClipsAtTime(clips, seconds)` que divide todo clipe que cruza o instante em duas pecas adjacentes na mesma camada, preservando `sourceStart` (ajustado pela diferenca), `fullStart/fullEnd`, `gainDb` e `layer`; `MainComponent::handleRecordingFinished` passou a chamar `splitClipsAtTime` em `captureStart` e `captureEnd` nos clipes existentes antes de adicionar o clipe novo na camada superior (o snapshot de undo/redo pre-take continua com os clipes originais sem divisao). O audio continua resolvido por camada (mais alta vence, camadas nao somadas) e o crossfade de 10 ms nas bordas do clipe novo continua usando o audio antigo do pedaco oculto (meio) que fica guardado na camada de baixo; nada e apagado dos WAVs. No `WaveformPanel`, `visibleClipSegments` resolve os trechos efetivos por camada (subtraindo intervalos cobertos por camadas superiores) e `clipRectForSpan` desenha todos em UMA linha por pista (sem sublinhas empilhadas por camada e sem rotulos `L1`/`L2`), com hit-test/aparar/mover/fatiar/duplicar/deletar e clip gain operando nesses segmentos visiveis (o preview de arraste usa retangulo proprio); o pedaco antigo oculto nao aparece enquanto a take nova cobre o trecho. Build Release OK e `--clips-selftest` passou (`OVERALL: OK`) com a nova secao `[Clip replace split]` (split em esquerda/meio/direita preservando source, full range e ganho) e `--amp-selftest`, `--tuner-selftest`, `--drums-selftest` e `--sampled-selftest` tambem passaram (`OVERALL: OK`). No teste ao vivo em projeto temporario `RecReplaceTest` (WAV de 6 s, pasta `tr256-undo-test`, sem tocar em `Documentos/TR-256`, `%APPDATA%\TR-256` nem `Samples/`): com a pista 1 em Solo, a linha unica mostrou o clipe base `[0..6]`; click no playhead em ~2,61 s, REC, ~0,8 s e REC novamente (playback segue em PLAY) gerou no `.rec` os clipes `[0..2,610]`, `[2,610..3,620]` e `[3,620..6,0]` na camada 0 mais o clipe novo `[2,610..3,620]` na camada 1 com `Pista 1 camada 1.wav`; a waveform desenhou uma unica linha com as tres pecas lado a lado (antiga | nova | antiga), sem linhas empilhadas nem `L1`/`L2`. Selecionar e deletar o clipe novo removeu so o clipe da camada 1, deixando as tres pecas da camada 0 cobrindo `[0..6]` de novo (audio antigo revelado, WAVs intactos); o botao UNDO restaurou o estado anterior a exclusao (take novo e pecas da camada 0 de volta). README (clipes de overdub/Solo, gravacao/overdub, tabela de arquivos e este log) atualizado.

- **Botoes RENAME/DELETE do painel PROJECT trocados por icones - build, autotestes e ao vivo**: em `ProjectsPanel.cpp`, os botoes de texto de cada linha foram reduzidos de 62x24 para **30x24** (`rowDeleteWidth`/`rowRenameWidth = 30`, mesmo gap 6 e margem 8) e passaram a desenhar glifos vetoriais 14x14: **lapis** em creme para RENAME (`paintEditIcon`, corpo/cap em traco arredondado) e **lixeira** em coral para DELETE (`paintTrashIcon`, tampa/alca/corpo/duas nervuras em traco arredondado), mantendo os fundos/contornos translucidos (creme 0.10/0.38 e coral 0.13/0.45); o espaco livre para o nome do projeto aumentou (~64 px) e os hit-tests de `listBoxItemClicked` usam os mesmos retangulos reduzidos. Build Release OK e `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). No teste ao vivo em `RecReplaceTest` com o painel PROJECT aberto (`tr256-undo-test`, sem tocar em `Documentos/TR-256`, `%APPDATA%\TR-256` nem `Samples/`): a lista mostrou lapis e lixeira em cada linha sem textos RENAME/DELETE nem sobreposicao com os nomes; clicar no lapis da linha `AmpTest` abriu o dialogo `Rename project` com `AmpTest` preenchido, e clicar na lixeira abriu `Delete project` com a confirmacao habitual; ambos cancelados com Esc sem alterar projetos. README (painel PROJECT, paleta, tabela de arquivos e este log) atualizado.

- **Etiqueta OPEN removida da linha do projeto aberto - build, autotestes e ao vivo**: em `ProjectsPanel::paintListBoxItem`, o texto `OPEN` e a reserva de 46 px (`tagWidth`) foram removidos; o projeto aberto continua destacado apenas pela cor verde (barra lateral de 3 px, ponto, nome e `CURRENT PROJECT` no topo), e o nome agora usa o espaco extra ate os icones de lapis/lixeira (`nameRight = renameLeft - 6`). Build Release OK e `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). No teste ao vivo em `RecReplaceTest` com o painel PROJECT aberto (`tr256-undo-test`, sem tocar em `Documentos/TR-256`, `%APPDATA%\TR-256` nem `Samples/`): rolando a lista ate `RecReplaceTest`, a linha aberta apareceu com barra/ponto/nome verdes e sem nenhum texto `OPEN`, com os nomes mais largos e os icones de lapis/lixeira alinhados a direita. README (painel PROJECT, paleta, tabela de arquivos e este log) atualizado.

- **PAUSE e STOP durante gravacao param o playback (REC continua em PLAY) - build, autotestes e ao vivo**: `MainComponent::finishRecordingFromTransport(bool pausePlayback)` centralizou o encerramento de take: chama `engine.finishRecordingKeepPlaying()`, opcionalmente `engine.pause()`, `handleRecordingFinished()`, `syncArmButtons()` e atualiza o status (`Playing` ou `Paused`). `handleToggleRecord` (botao REC e tecla `R`) usa `pausePlayback=false` (continua em PLAY); o botao PAUSE e `handleTogglePlay` (botao PLAY/tecla Espaco) durante o estado recording passaram a usar `pausePlayback=true`, finalizando a take e deixando o transporte em **PAUSED** no ponto atual; STOP/Esc continuam usando `handleStop()`/`engine.stop()` (finalizam a take, param e voltam o contador a 0). Build Release OK e `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). No teste ao vivo em `RecPauseStopTest` (WAV base de 6 s, pasta `tr256-undo-test`, sem tocar em `Documentos/TR-256`, `%APPDATA%\TR-256` nem `Samples/`): REC + PAUSE encerrou a take (status `Paused`, contador congelado em `00:00:90` em duas capturas separadas por 700 ms, `Pista 1 camada 1.wav` salva, clipes da camada 0 divididos em `[0..0,906]`/`[0,906..6]` e take na camada 1 `[0..0,906]`); STOP voltou a `Stopped`/`00:00:00`; um segundo REC + STOP apos ~0,9 s tambem finalizou e salvou a take (`Pista 1 camada 2.wav`, camada 2 `[0..0,906]`), deixando o transporte parado e o contador em `00:00:00` estavel. README (transporte, secao de gravacao, atalhos Espaco/R, tabela de arquivos e este log) atualizado.

- **Medidores de reducao de ganho dos canais apagados no MUTE - build, autotestes e ao vivo**: em `MixProcessor::processBlock`, `trackReductionDb[t]` passou a armazenar `audible ? juce::jmax(0.0f, -compGain) : 0.0f`, onde `audible = ! s.mute && (! anySolo || s.solo)`; com isso os LEDs de reducao de ganho do compressor do canal ficam apagados quando o canal esta em MUTE (ou silenciado pelo SOLO de outro canal) e voltam a mostrar a reducao quando o canal fica audivel; o estado interno do compressor (`d.compGainDb`) continua sendo processado normalmente para nao haver salto ao desmutar, e o medidor de nivel (`trackPeak`) nao foi alterado. Build Release OK e `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). No teste ao vivo em `MuteGrMeterTest` (WAV de 6 s com seno 0,8, `compAmount=1` na pista 1, pasta `tr256-undo-test`, sem tocar em `Documentos/TR-256`, `%APPDATA%\TR-256` nem `Samples/`): com PLAY os quatro LEDs de reducao do canal 1 acenderam; clicar em **M** (MUTE) aceso apagou todos os LEDs de reducao do canal; clicar novamente em **M** com o transporte ainda tocando religou os LEDs imediatamente. README (secao COMPRESSOR, tabela de arquivos e este log) atualizado.

- **Chaves descritivas (sem nome de cor) no `colors.json` - build, autotestes e ao vivo**: o schema do `colors.json` passou a usar chaves que descrevem o papel/componente da cor, para que nenhum componente fique preso a uma cor específica: em `colours`, `panelBackground`, `border`, `borderSubtle`, `textPrimary`, `textMuted`, `surfaceInset`, `accentPrimary`, `accentSecondary`, `accentPositive`, `accentEffect`, `timelineTick` e `meterTick` (além de `windowBackground`); em `light`, `panelBackground`, `knobHighlight`, `knobShadow`, `controlBackground`, `textPrimary`, `textMuted`, `divider`, `displayText`, `waveformTrace`, `waveformTrim`, `waveformPunch` e `foreground`; em `dark`, `displayText`, `displayHighlight`, `waveformTrace`, `counterText`, `meterLow`, `meterMid` e `meterHigh`. O loader em `Theme.cpp` aceita as chaves antigas com nome de cor (`coral`, `blue`, `green`, `orange`, `cream`, `displayGreen`, `counterRed`, `meterGreen`, `knobMetalLight` etc.) como aliases para não quebrar arquivos existentes; quando a chave descritiva e o alias estão presentes, a descritiva prevalece. Os `colors.json` padrão de `skins/Analog_01` e `skins/light` foram atualizados para as chaves descritivas. No build Release em projeto temporário, trocar apenas chaves novas (`dark.waveformTrace` verde, `dark.displayText` magenta, `dark.counterText` ciano, `dark.meterLow/Mid/High` e `colours.accentPrimary` verdes) e pressionar **F5** aplicou tudo na hora (waveform verde, nomes/badges magenta, contador ciano, LEDs/knobs atualizados; contagem de pixels confirmou coral 137->verde 137, display 80->magenta 80 e vermelho 7753->ciano 7753); um arquivo só com o alias legado `dark.displayGreen` ciano continuou deixando os nomes ciano e resetou o restante aos padrões; com `dark.displayText` magenta e `dark.displayGreen` ciano juntos, o magenta prevaleceu (80 px magenta, 0 ciano); o arquivo padrão restaurado foi recarregado com F5 e o `.rec`/áudio não foram alterados. `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`).

- **Botões ativados da waveform no mesmo tom da waveform - build, autotestes e ao vivo**: `WaveformPanel.cpp` ganhou `waveformInkColour()` (retorna `dark::waveformInk` no Analog_01 ou `light::waveformInk` no Light) usado no construtor e em `refreshThemeColours()` para os seis botões `GRID`, `[--]`, `IN`, `OUT`, `PUNCH IN` e `PUNCH OUT`; em `MarkerButton::paint`, o estado ativo sobre a superfície do display passou a usar o `accent` exato para borda e texto (sem `brighter`), mantendo o fundo de pílula escura tingido com 22% da cor. Assim os botões acesos acompanham o mesmo tom da waveform e também mudam junto quando `dark.waveformTrace` é alterado no `colors.json` e recarregado com **F5**. Build Release OK; `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). Teste ao vivo em projeto temporário: com os seis botões acesos (GRID, IN, `[--]`, OUT, PUNCH IN e PUNCH OUT) a borda/texto ficaram no marrom da waveform (`#9e6c4a`) e, trocando `dark.waveformTrace` para verde e pressionando F5, o botão ativo passou para o mesmo verde da waveform; arquivo padrão restaurado e conferido.

- **Grid minimalista em tracinhos nas bordas superior/inferior com subdivisões de tempo - build, autotestes e ao vivo**: em `WaveformPanel::paint`, o bloco do grid deixou de desenhar linhas verticais completas e passou a desenhar `drawEdgeTick` apenas nos cantos superior e inferior do visor: os compassos (`4 × 60 / BPM`, 120 BPM = 2 s) usam tracinhos de 8..13 px (13 px num visor de 86 px), 1,3 px de espessura e alpha 0,52 na cor da waveform (`dark.waveformInk`/`light.waveformInk`); as subdivisões de tempo (4 tempos por compasso, ou seja, 3 tracinhos internos entre compassos) usam tracinhos de ~55% desse comprimento, 1,0 px e alpha 0,26, e são omitidas automaticamente quando o espaçamento entre tempos fica abaixo de 6 px. O snap continua por compasso (subdivisões apenas visuais); o tooltip e o comentário de `setGridEnabled` foram atualizados. Build Release OK; `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). Teste ao vivo em projeto temporário (120 BPM, 6 s): com **GRID** ligado por `/`, a comparação pixel a pixel contra o grid desligado mostrou alterações só nas faixas superiores/inferiores do visor (sem nenhuma coluna de linha completa), com compassos a cada ~458 px (2 s) mais longos/fortes e 3 subdivisões de tempo a cada ~114 px (0,5 s) entre eles; desligar o GRID removeu todos os tracinhos.

- **Janela principal abre em primeiro plano no Windows - build e teste ao vivo**: o `MainWindow` (em `Source/Main.cpp`) chama `toFront(true)` e, no Windows, `forceWindowToForeground(hwnd)` depois de `setVisible(true)`/`updateTitleBarTheme()` e antes de `grabKeyboardFocus()`: a funcao anexa a fila de entrada da thread da janela em primeiro plano (`AttachThreadInput`), restaura/mostra a janela (`ShowWindow(SW_RESTORE/SW_SHOW)`), chama `SetWindowPos(HWND_TOP, SWP_NOMOVE|SWP_NOSIZE|SWP_SHOWWINDOW)`, `BringWindowToTop`, `SetForegroundWindow`, `SetActiveWindow` e `SetFocus`, e desanexa; nada de `always-on-top`, apenas ativacao unica na abertura. Motivo: o JUCE mostra peers top-level com `ShowWindow(..., SW_SHOWNA)` (sem ativar) e `toFront(true)` do JUCE so chama `BringWindowToTop`, que respeita o foreground lock do Windows e deixava o TR-256 atras da janela/terminal que o iniciou. Antes do ajuste, `Start-Process TR-256.exe` deixava o PID lancado (ex.: 5716) atras de outra janela (foreground de outro PID); depois do ajuste, o PID lancado (ex.: 26216) era o proprio `GetForegroundWindow()` e a captura mostrou a janela do TR-256 na frente. Build Release OK e `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). README (tabela de arquivos e este log) atualizado.

- **Botão CENTER no display da waveform (centralizar playhead e rolar a waveform) - build, autotestes e ao vivo**: `WaveformPanel` ganhou o botão `centerButton` ("CENTER", pílula de 54 px entre GRID e IN, mesmo realce ativo no tom da waveform via `MarkerButton`), o estado `centerPlayheadEnabled`/`centerSpanSeconds`, os métodos públicos `setCenterPlayheadEnabled`/`isCenterPlayheadEnabled`/`toggleCenterPlayhead` e os helpers `defaultCenterSpanSeconds`/`applyCenteredPlayheadView`. Ao ligar, se a visão está na linha do tempo inteira escolhe uma janela de metade da linha do tempo limitada a 1..8 s (4 s com timeline vazia); se já havia zoom horizontal preserva o span atual. Em `setOverview` (playback/gravação/seek, exceto durante arraste de seek), `setTimelineSeconds`, `zoomAtX` e `resetView` o enquadramento é recalculado para manter o playhead no centro horizontal do visor e rolar a waveform através dele, com clamp nas bordas 0/fim (e dentro do trecho IN..OUT quando `[--]` está aceso); o arrasto com botão do meio é ignorado nesse modo e a roda do mouse continua fazendo zoom mantendo o centro. O estado é só da sessão (não persistido em `%APPDATA%`/`.rec`). Build Release OK; `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). No teste ao vivo em projeto temporário (`RecReplaceTest`, 6 s, 120 BPM, pasta `tr256-undo-test`): clicar em CENTER acendeu o botão no tom da waveform e enquadrou a janela 0..3 s (playhead na borda esquerda); durante PLAY o playhead ficou fixo no centro do visor (~x=958 na captura 1920x1080) enquanto os limites dos clipes deslizavam para a esquerda e o contador avançava, e a pausa manteve a janela centralizada; clicar novamente em CENTER apagou o botão, manteve a janela atual e, pressionando **Home**, o playhead foi para 0 sem recentralizar (limites dos clipes inalterados), confirmando que o seguimento automático parou. README (seção Waveform, botões do visor, tabela WaveformPanel e este log) atualizado.

- **CENTER centralizado desde o início do áudio (inclusive com `[--]`/trim ativo) - build, autotestes e ao vivo**: `WaveformPanel::applyCenteredPlayheadView` deixou de limitar `start` a `[0, timeline - span]` e também removeu o clamp dentro de IN..OUT quando `[--]` está aceso, então o playhead fica exatamente no centro do visor em `t = 0`, no início do trecho IN (trim) e no fim da linha do tempo, com `viewStart` negativo (margem vazia antes do áudio) ou `viewEnd` além do fim (margem depois); `viewFollowsTimeline` fica `false` no modo centralizado. Em `WaveformPanel::paint`, `hideOutsideTrim` passou a ser desligado quando CENTER está aceso, então o trecho fora de IN..OUT aparece escurecido (com marcadores) em vez de sumir ou deixar o visor em branco; o playback continua limitado a IN..OUT quando `[--]` está ativo. Build Release OK; `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). Teste ao vivo em `RecReplaceTest` (6 s, 120 BPM, pasta temporária): sem trim, com o playhead em 0, CENTER mostrou o início do clipe/playhead no centro; após ~1,2 s de PLAY e pausa o clipe deslizou para a esquerda com o playhead fixo no centro. Com `trimStart=1.5`/`trimEnd=4.5` e `waveform-view.txt=on` (reproduzindo o projeto `Yesterday` com `[--]` aceso), clicar em CENTER mostrou o áudio a partir do centro; com PLAY a partir do IN o playhead ficou fixo no centro (~x=708 no crop) enquanto a waveform passava por ele, em vez de grudar na borda esquerda. `README.md` atualizado; nenhum `.rec`/WAV ou preferência de `%APPDATA%\TR-256` foi alterado.

- **Botões MIX A, MIX B e BYPASS global na barra superior - build, autotestes e ao vivo**: a `Toolbar` ganhou três botões de texto (`MIX A`, `MIX B`, `BYPASS`) à esquerda de `MONITOR`, com o mesmo preenchimento azul de toggle ativo e tooltips. `MainComponent` mantém `mixSnapshots[2]`/`activeMixSlot` (A=0, B=1): ao abrir/criar um projeto e no preview os dois slots são inicializados com o mix atual e A fica ativo; `captureMixSnapshot()` guarda o `MixSnapshot` completo (12 pistas + master + reverb) e `applyMixSnapshot()` restaura tudo menos `armed`, `inputSource` e `channelColour` (identidade/roteamento/armamento preservados). `parametersChanged`/`parametersToggled`/`reverbChanged`/`applyHistoryState`/`moveChannel` atualizam o slot ativo via `storeActiveMixSnapshot()`; clicar no outro slot salva o atual, aplica o snapshot guardado, atualiza UI/clipes/picos e marca o projeto como sujo; o estado é só da sessão. O `BYPASS` alterna `parameters.mixBypass` (`MixSnapshot::bypass` transiente): em `MixProcessor::processBlock`, quando ligado, pula HPF/EQ/compressor de canal, reverb e EQ/compressor/saturação/limiter do master (mantendo faders, pans, MUTE/SOLO, input gain e fader master/GAIN OUT) e zera os medidores de redução; `AudioEngine` e `MixdownExporter` pulam o insert AMP + post-FX quando `snapshot.bypass`, então playback ao vivo e `EXPORT MIX` usam a mesma mix crua. Build Release OK; `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). Teste ao vivo em projeto temporário (`RecReplaceTest`, pasta `tr256-undo-test`): a barra mostrou `MIX A` aceso em azul, `MIX B` e `BYPASS` neutros; clicar em MUTE da pista 1 gravou o mute no slot A; clicar em `MIX B` apagou o M (M normal) e acendeu B; clicar em `MIX A` restaurou o M aceso. Com `EXPORT MIX` no painel lateral, a mix com BYPASS desligado gerou `RecReplaceTest (mix).wav` SHA-256 `DA032F73...` (pico 0,1350, rms 0,0954); ligar `BYPASS` (botão azul) e exportar gerou `(mix) 2.wav` com SHA `E6F27BA0...` (pico 0,0521, rms 0,0367); desligar `BYPASS` e exportar de novo gerou `(mix) 3.wav` com o mesmo SHA `DA032F73...` do primeiro, confirmando o bypass e o retorno exato. Nenhum WAV/`.rec` de `Documentos/TR-256` nem preferência de `%APPDATA%\TR-256` foi alterado.

- **Barra superior compactada: um botão MIX A/B e BYP abreviado - build, autotestes e ao vivo**: a `Toolbar` trocou os botões `MIX A`/`MIX B` por um único `mixABButton` (sempre aceso em azul) cujo rótulo mostra o slot ativo (`MIX A` ou `MIX B`) e cujo clique dispara `onMixABToggled` (o `MainComponent` chama `selectMixSlot` com o slot oposto); `setMixSlot` atualiza o texto e o tooltip (`Mix A active - click to switch to Mix B` / vice-versa) e reposiciona o layout. O botão de bypass passou a exibir **BYP** (texto `Byp`, tooltip completo `Bypass all mix processing...`), mantendo o mesmo `setMixBypass`/`toggleMixBypass`. Build Release OK; `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). Teste ao vivo em `RecReplaceTest` (pasta temporária): a barra passou a mostrar `MIX A` azul + `BYP` neutro à esquerda do MONITOR; clicar em `MIX A` alternou para `MIX B` (texto azul) e o clique seguinte voltou para `MIX A`, mantendo os snapshots A/B e o toggle de bypass funcionando. Nenhum `.rec`/WAV de `Documentos/TR-256` ou preferência de `%APPDATA%\TR-256` foi alterado.

- **Projeto vazio criado de template com o mesmo espaço de timeline do projeto vazio - build, autotestes e ao vivo**: causa raiz: `MainComponent::loadProject` chamava `engine.clearTrack` mas não limpava `trackClips` antes de calcular `getTrackDurationSeconds`; ao criar um projeto novo vazio a partir de um projeto aberto, os clipes antigos faziam `hasClipsData=false` gerar clipes-fantasma `[0..duração antiga]` (dando a falsa timeline para play/grid), enquanto o projeto vindo de template (`.rec` com `clips: []`, `hasClipsData=true`) ficava com duração 0 e o motor recusava PLAY com `No recorded audio`. Correções: `loadProject` agora zera `engine.setTrackClips(t, {})` junto com `clearTrack(t)` antes de ler durações (sem herdar clipes); `AudioEngine::getTimelineLengthSeconds()` retorna `emptyProjectTimelineSeconds = 8.0` quando não há áudio/clipes em nenhuma pista (e usa `max(8, playhead)` durante gravação nesse estado), valendo para projetos vazios e criados de template até o primeiro áudio existir. Build Release OK; `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). Teste ao vivo em pasta temporária: projeto vazio aberto em pasta nova mostrou o grid completo em tracinhos (compassos de 2 s + subdivisões sobre 8 s) e `PLAY` saiu de `Stopped`; projeto criado a partir do template `Acustico 01` (`.rec` copiado do `.rectpl`, sem áudio) mostrou o mesmo grid de 8 s e ficou `Playing` com o playhead avançando (~1,5 s) ao pressionar Espaço; criar `New Project` pelo painel PROJECT a partir de um projeto com áudio gravou `clips: []` e `durationSeconds: 0` em todas as 12 pistas (sem clipes-fantasma) e manteve a timeline padrão de 8 s. README atualizado; nenhum arquivo de `Documentos/TR-256` ou preferência de `%APPDATA%\TR-256` foi alterado.

- **Clique no painel principal tira o foco dos editores do painel lateral - build, autotestes e ao vivo**: adicionado `MainAreaFocusMouseListener` (em `MainComponent.cpp`) registrado em todos os componentes do `Stage` via `stage->addMouseListener(listener, true)` e removido no destrutor; em `mouseDown`, se há painel lateral aberto (`isSidePanelOpen()`), o clique não é dentro de nenhum dos painéis laterais (PROJECT/LYRICS/HACK/SETTINGS/EXPORT) nem dentro de um `TextEditor` do painel principal, e o foco atual está em um componente do painel lateral (ou nulo), chama `MainComponent::grabKeyboardFocus()`. Clicar dentro do painel lateral ou em editores de texto principais (renomear pista) não é interferido. Build Release OK; `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). Teste ao vivo em `RecReplaceTest` (pasta temporária): abrir **LYRICS**, clicar no editor e teclar `/` digitou `/` no texto (1 char) sem acionar o GRID; clicar no painel principal (área dos canais) e teclar `/` acionou o GRID sem fechar o painel; em seguida `Espaço` iniciou o PLAY (`Playing`, contador `00:00:89`) com o painel lateral ainda aberto, confirmando que os atalhos voltaram a responder. Nenhum arquivo de `Documentos/TR-256` ou preferência de `%APPDATA%\TR-256` foi alterado.

- **Foco do teclado restaurado ao voltar para a janela (Alt+Tab, barra de tarefas, barra de título) - build, autotestes e ao vivo**: reproduzido o caso em que outro app está em primeiro plano e a janela do TR-256 é ativada clicando na barra de título nativa: `GetForegroundWindow()` vira o HWND do TR-256 mas o JUCE fica sem `Component::getCurrentlyFocusedComponent()` (o tratamento `WM_SETFOCUS` com `gotMouseActivate` é adiado até um evento de mouse no cliente), então `offerKeyMessageToJUCEWindow` descarta as teclas até clicar no console. Correções: `MainWindow::activeWindowStatusChanged()` (em `Source/Main.cpp`) agenda via `MessageManager::callAsync` o `grabKeyboardFocus()` do conteúdo quando `isActiveWindow()` fica verdadeiro e não há modal bloqueando (também tira o foco de editores dos painéis laterais ao voltar por Alt+Tab); no `MainComponent::timerCallback()` (60 Hz, `#if JUCE_WINDOWS`) foi adicionada uma verificação de segurança que, quando `GetForegroundWindow() == HWND do peer`, não há modal e o componente focado é nulo ou de outro peer, chama `grabKeyboardFocus()`. Build Release OK; `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). Teste ao vivo em `RecReplaceTest` (pasta temporária): antes do ajuste, ativar o bloco de notas e clicar na barra de título do TR-256 deixava `/` e `Espaço` sem efeito (GRID apagado, contador 00:00:00); depois do ajuste, a mesma sequência ligou o GRID (tracinhos visíveis/botão aceso) e `Espaço` iniciou o PLAY (`Playing`, contador `00:00:89`) sem clique no cliente. Com o editor do painel **LYRICS** focado e alternando Notepad -> TR-256 por Alt+Tab, `/` e `Espaço` voltaram a acionar o painel principal (GRID ligado e `Playing`) em vez de digitar no editor, mantendo o painel lateral aberto. Nenhum arquivo de `Documentos/TR-256` ou preferência de `%APPDATA%\TR-256` foi alterado.

- **Estado do GRID persistido no projeto (schema 10) - build, autotestes e ao vivo**: `ProjectState` ganhou `bool gridEnabled { false }` e o `.rec` subiu para **schema 10** com o campo opcional `gridEnabled` (projetos schema 1..9 sem o campo carregam `false`); `asTemplate` zera `gridEnabled` (template não herda o grid). No `WaveformPanel`, `onGridChanged(bool)` é chamado apenas pelo `toggleGrid()` do usuário (botão GRID ou atalho `/`), nunca pelo `setGridEnabled()` programático da carga; no `MainComponent`, `gridChanged()` atualiza `project.gridEnabled` e chama `markProjectDirty()` (autosave), `loadProject()` aplica `stage->waveform.setGridEnabled(project.gridEnabled)` depois de restaurar a visão, e `applyHistoryState()` preserva o estado vivo do GRID (continua fora do undo/redo). Build Release OK; `--amp-selftest`, `--tuner-selftest`, `--clips-selftest` (nova seção `[Grid persistence]`: default false, round-trip schema 10, legado schema 9 = false, template zera), `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). Teste ao vivo em cópia temporária de `RecReplaceTest` (schema 9, grid começou desligado): `/` ligou o GRID (tracinhos e botão aceso) e após o autosave o `.rec` ficou com `schemaVersion: 10` e `gridEnabled: true`; fechar e reabrir o projeto restaurou o GRID aceso/tracinhos; `/` desligou e o autosave gravou `gridEnabled: false`. README (Waveform/GRID, formato `.rec`, templates, atalhos, exemplo JSON, autotestes, tabela de arquivos e este log) atualizado; nenhum arquivo de `Documentos/TR-256` ou preferência de `%APPDATA%\TR-256` foi alterado.

- **Janela recentralizada ao abrir o painel lateral - build, autotestes e ao vivo**: em `MainWindow::updateWindowForContentAspect` (`Source/Main.cpp`), o cálculo que antes preservava `bounds.getX()/getY()` e só crescia para a direita passou a chamar `bounds.setCentre(workArea.getCentre())` e depois limitar o retângulo às bordas da área útil do monitor. Assim abrir PROJECT/LYRICS/HACK/SETTINGS/EXPORT (painel lateral +441 px lógicos) mantém a escala e centraliza a janela no monitor em vez de deslocá-la só para um lado. Build Release OK; `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). Teste ao vivo em `RecReplaceTest` (pasta temporária, monitor 1920x1080 com workArea 1920x1032 centro x=960): janela fechada com retângulo `216..1704` (centro x=960) e, após clicar em PROJECT, janela aberta com retângulo `33..1887` (centro x=960) — o centro horizontal permaneceu no centro da área útil também com o painel lateral aberto. Nenhum arquivo de `Documentos/TR-256` ou preferência de `%APPDATA%\TR-256` foi alterado.

- **Contador centralizado de verdade na janela preta do display - build, autotestes e ao vivo**: no teste ao vivo anterior o contador ficava alguns pixels fora do centro da janela renderizada. Causa: `CounterPanel::paint` centralizava pela caixa de layout do `GlyphArrangement` (folgas laterais e ascent/descent da fonte), que não coincide com o centro óptico dos segmentos, e `DeckPanel::resized` posicionava o overlay em `(47, 652, 612, 147)` enquanto a janela preta do faceplate Analog_01 tem centro em ≈ `(1452, 777.5)` no canvas (não `(1453, 780.5)`). Correções em `Source/UI/DeckPanel.cpp`: o overlay passou para `(46, 649, 612, 147)` para casar com a janela visível, e `CounterPanel::paint` calcula `opticalDx/opticalDy = centro da caixa de layout - centro dos contornos reais` sobre `00:00:00` e aplica o mesmo deslocamento ao fantasma e ao contador vivo, mantendo as células fixas (sem tremer entre valores). Build Release OK; `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). Teste ao vivo em `RecReplaceTest` (pasta temporária): em repouso (`00:00:00`) a caixa dos pixels acesos ficou com centro geométrico `(1398.50, 695.00)` na captura 1920x1080, idêntico ao centro geométrico da janela preta visível `(1398.50, 695.00)` (antes ficava em `(1395.0, 697.5)`, ~3,5 px à esquerda e ~2,5 px abaixo); com o contador em `00:00:86` os dígitos vivos e o fantasma continuaram alinhados no mesmo centro. README (seção Contador e este log) atualizado; nenhum arquivo de `Documentos/TR-256` ou preferência de `%APPDATA%\TR-256` foi alterado.

- **Giro dos carretéis: cache completo, pré-carregamento e sincronia com o vblank - build, autotestes e ao vivo**: causa da diferença em relação ao viewport do Blender: `skin3d::tapeFrame` usava um cache LRU de apenas 24 quadros para um loop de 139, então no PLAY cada quadro pedido faltava no cache e o PNG 628×391 era decodificado na thread de UI (~77 decodificações/s a 200°/s), somado ao timer de 16 ms do JUCE (62,5 Hz, não alinhado ao vblank de 60 Hz do monitor) e à amostragem da sequência exportada. Correções: `Skin3D.cpp` agora mantém `TapeFrameCache` com todos os 139 quadros decodificados (limpo por geração no F5) e inicia um pré-carregamento em segundo plano com prioridade baixa na primeira pintura (fallback síncrono se o usuário pedir um quadro antes de ele chegar); `MainComponent` passou a dirigir `runUiFrame` por `juce::VBlankAttachment` no vblank do monitor, mantendo o timer de 60 Hz apenas como fallback quando não há vblank (critério de 80 ms sem callback). Build Release OK; `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). Teste ao vivo em `ReelFinal` (cópia temporária de `RecReplaceTest`): o pré-carregamento completou em ~2 s após a janela abrir (working set 125 MB em t+1 s, 242 MB em t+2 s, 375 MB em t+3 s e estável em ~379 MB em t+4/5 s, ou seja ~130 MB pelo cache completo dos 139 quadros); com um log temporário (depois removido) o laço de UI marcou exatamente 60 frames a cada 1000 ms no monitor de 60 Hz; em PLAY, duas capturas separadas por 250 ms diferiram em 18,1% dos pixels da janela do tape (18.1%, `meanAbsSum=17,7`), confirmando o giro, e após STOP + 1,8 s duas capturas separadas por 400 ms ficaram idênticas (`0%` de diferença, carretéis assentados); **F5** recarregou os assets sem fechar o app e o cache voltou a ~381 MB após o novo pré-carregamento. README (Deck/transporte, tabela de arquivos e este log) atualizado; nenhum arquivo de `Documentos/TR-256`, `%APPDATA%\TR-256` ou `Samples/` foi alterado.

- **Arquivos de skin em inglês (`ui_layout.svg`, `image_placements.txt`, `background.png`, `side-panel.png`) - build, autotestes e ao vivo**: `Skin3D.cpp` passou a procurar primeiro os nomes novos em inglês na pasta externa do skin e, como fallback legado, os nomes antigos (`areas_clique.svg`, `coordenadas_imagens.txt`, `background_completo.png`/`faceplate.png`, `Painel-lateral.png`/`lyrics_panel.png`). O parser de `image_placements.txt` passou a aceitar os rótulos ingleses `Element:`, `Bounds:`, `Width=` e `Height=` além dos antigos `Elemento:`, `Largura=` e `Altura=`; o parser de `ui_layout.svg` é o mesmo independente do nome do arquivo. Comentários e documentação atualizados para os nomes novos, mantendo a referência ao SVG embutido legado em `assets/ui3d-Analog_01/areas_clique.svg`. Build Release OK; `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). Teste ao vivo com a pasta externa `build/windows-vs2026/bin/skins/Analog_01` contendo `background.png`, `side-panel.png`, `ui_layout.svg` e `image_placements.txt`: o app abriu com o novo faceplate e os controles posicionados pelo `ui_layout.svg` novo, o painel PROJECT abriu normalmente usando o `side-panel.png`, e **F5** recarregou os assets sem fechar o app. README (seções de arquivos do skin, estrutura e este log) atualizado; nenhum arquivo de `Documentos/TR-256`, `%APPDATA%\TR-256` ou `Samples/` foi alterado.

- **Projeto renomeado para TR-256 em todo o código, assets e documentação - build, autotestes e ao vivo**: o projeto CMake/target passou a `TR256` com executável `TR-256.exe` (`PRODUCT_NAME "TR-256"`, `BUNDLE_ID "com.markovaudio.tr256"`), namespace C++ `tr256` em todos os fontes, classes/identificadores renomeados (`TR256Application`, `TR256LookAndFeel`, `isTR256ProjectFolder`, `TR256Data`/`TR256DataAnalog01`, `TR256_VERSION`, `IDI_TR256_ICON`), ícones `assets/icon/tr256.ico`/`tr256icon*.png`/`TR256.rc`, título da janela `TR-256 - 12-track tape recorder`, selo do painel HACK e rodapé SETTINGS `TR-256`, pastas de dados `%APPDATA%\TR-256` e `Documentos/TR-256`, identificadores JSON `TR256Project`/`TR256UndoHistory`, magic dos packs de samples `TR256PK1` (bytes iniciais dos 7 `.pack` atualizados) e referências na documentação e no `gravador-6-pistas-v3.html`. Build Release OK em `build/windows-vs2026/bin/TR-256.exe`; `--amp-selftest`, `--tuner-selftest`, `--clips-selftest`, `--drums-selftest` e `--sampled-selftest` passaram (`OVERALL: OK`). Teste ao vivo em pasta temporária `tr256-undo-test/LiveTest`: o app abriu com título `TR-256 - 12-track tape recorder`, faceplate e layout externos novos, e ao fechar gravou `LiveTest.rec` com `"format": "TR256Project"` e `"model": "TR-256"`; `%APPDATA%\TR-256\audio-device.xml` foi criado e os dados antigos existentes permaneceram intactos (sem migração automática). README e repositório GitHub atualizados para TR-256.

## Limitações conhecidas / ideias futuras
- O simulador de amplificador (`AMP`) é um **insert por canal** minimalista e
  mono (duas saidas L/R iguais antes dos FX pos-amp), com dois racks pos-amp
  separados: **CHORUS** (enable, rate 0,1..5 Hz, depth 0..6 ms, mix; base de
  12 ms, LFO em 90° L/R) e **DELAY** (enable, tempo 60..900 ms com +60 ms no
  canal direito, feedback 0..90%, tone 0,8..8 kHz passa-baixa no caminho de
  feedback, mix). Nao ha sincronismo de tempo/BPM, LFO por nota, tap-tempo,
  filtro por modelo no chorus/delay ou roteamento independente por banda; a
  saida usa um modelo
  CLEAN/CRUNCH/LEAD/BASS escolhido no painel lateral,
  entrada física IN1/IN2, sem oversampling, IRs, plugins ou automação/MIDI;
  o WAV/layer guarda o sinal cru e o amp é aplicado na monitoração, no
  playback e na exportação. Não há amostras de IR nem processamento estéreo
  independente L/R (pistas estéreo são somadas para mono antes do amp).

- O afinador do painel **AMP** é cromático e mostra a nota mais próxima em uma
  faixa ~30..1500 Hz (cobre as fundamentais de guitarra e baixo): não gera tom
  de referência, não tem presets de afinação por corda nem silencia a saída
  durante a afinação; ele analisa apenas a entrada física **IN1**/**IN2**
  selecionada no canal (não o áudio já gravado/em playback) e não distingue
  qual corda foi tocada quando duas notas compartilham o mesmo pitch.
- Metrônomo fixo em **4/4** (acento no 1º tempo), sem subdivisões, contagem de
  entrada (count-in) ou sons alternativos.
- Os oito instrumentos virtuais (`PIANO`, `S.PIANO`, `S.BASS`, `KICK`, `SNARE`,
  `HI-HAT`, `TOMS`, `CYMBAL`) são **globais** e recebem o mesmo MIDI 1.0 canal
  comum em qualquer canal 1–16 (Note On/Off com velocity, CC64 sustain e All
  Notes Off; a bateria é one-shot e ignora Note Off/CC64, com choke interno do
  hi-hat aberto 46 ao chegar 42/44): não implementam pitch bend/aftertouch/MPE/
  MIDI 2.0 nem gravação de eventos MIDI na timeline, e pistas armadas com a
  mesma fonte compartilham o mesmo sinal (não há separação de vozes por pista).
  O controlador precisa ser MIDI USB/WinMM visível no Windows; mudanças de porta
  são tratadas pelo botão **REFRESH** e pela atualização automática da lista
  com a janela de áudio aberta.
- Os instrumentos sampleados são derivados compactos dos bancos **Salamander
  Grand Piano V3** (**CC-BY 3.0**, crédito obrigatório), **Finger Bass YR**
  (**CC0 1.0**) e dos WAVs da pasta `Drums` em
  `Arquivos Multitrack/Samples/Drums` (ver `assets/samples/CREDITS.txt`), sem
  parser SFZ/SF2 nem plugins VST/AU/CLAP. O piano é mono
  16-bit 48 kHz com 6 das 16 camadas originais (1, 4, 7, 10, 13, 16 remapeadas),
  caudas cortadas em ~−55 dB / limite 6 s; não usa os samples de release,
  ressonância ou pedal do SFZ, nem filtros `cutoff`/loops (toca com decaimento
  natural + envelope de release). O baixo usa as 12 amostras E1..D#2 em mono
  16-bit 32 kHz com transposição da amostra mais próxima fora da faixa
  original. A bateria usa as 46 amostras da pasta `Drums` em mono 16-bit
  44,1 kHz, sem corte de cauda, nível normalizado por peça e 5 packs embutidos
  (~4,5 MB; ~16,3 MB de RAM em `int16`), 64 zonas no mapa GM. Limitações da
  bateria: não há amostra de meio-aberto; cada tom tem 3 camadas de velocidade
  e as notas GM 43/45/47/50 são aliases (41/43 = Tom3, 45/47 = Tom2,
  48/50 = Tom1); 37 usa `CrossStick`, 38 usa `Snare` + `SnareChost` (ghost em
  baixas velocidades), 40 usa `SnareOpen`, 55 reusa `Crash3` (não há splash
  dedicado) e 51/59 reusam `RideEdge`; não há choke/mute de pratos nem de tons,
  nem controle de volume/afinação por peça em runtime além dos knobs/faders da
  pista. O kit também não usa samples de vazamento/ambiência separados nem as
  peças não mapeadas (ex.: cowbell/tamborim). A pasta `Samples/UprightPianoKW...`
  antiga ficou no workspace sem uso (o pack do piano agora é só Salamander).

- A edição de clipes é **não destrutiva** (fatiar, duplicar, mover, aparar e
  deletar só alteram `.rec`/clipes em memória; nenhum WAV de camada é
  reescrito) e entra no undo/redo junto com os demais passos do projeto.
  Limitações: mover e
  duplicar permanecem na **mesma camada** (não se arrasta um clipe para outra
  pista/camada); a cópia é sempre criada para a direita, no próximo espaço
  livre; o corpo do clipe só é arrastado dentro da largura atual da linha do
  tempo (a duplicação pode estendê-la além do WAV cru, mas o áudio referenciado
  continua sendo o trecho original via `sourceStart` — não há cópia física de
  samples para o WAV); o snap é por **compasso** (4/4 no BPM do metrônomo), sem
  subdivisões (`1/2`, `1/4` etc.), e o GRID (que também controla o snap) não é
  persistido no `.rec`.
- O undo/redo usa snapshots em RAM e persistidos em `<projeto>/History/` (até
  50 passos): takes de gravação/overdub e punch guardam cópias do áudio das
  pistas armadas (base e todas as camadas existentes) em RAM e, após a
  gravação do histórico, em WAVs `History/audio/<hash>.wav` (conteúdo idêntico
  compartilha o mesmo WAV), então muitas takes longas no histórico aumentam o
  uso de memória e o espaço em disco da pasta `History/`. Importar WAV ou
  **Limpar pista** zera o histórico e apaga `History/`; trocar de projeto salva
  o histórico do projeto anterior e carrega o do próximo (não há undo/redo de
  take enquanto o transporte está gravando). **Todas as
  takes são não destrutivas**: REC normal e punch em pista com conteúdo gravam
  numa nova camada/arquivo `Pista N camada K.wav`; a base `Pista N.wav` só é
  usada quando a pista está totalmente vazia. Cada camada adicional fica na RAM
  e no disco (não há controle de volume por camada, botão para apagar o
  arquivo de uma camada nem importação manual de camadas; deletar um clipe
  apenas o esconde, como no áudio base). A **camada de cima é a única
  ouvida/exportada** onde seu clipe existe (as camadas não são somadas, exceto
  no crossfade de 10 ms das bordas); encolher ou deletar esse clipe revela a
  camada de baixo. Limitações: um clipe não pode crescer além do seu intervalo
  original `fullStart..fullEnd`; apagar todos os clipes de todas as camadas
  deixa a pista em silêncio.
- A biblioteca do painel de projetos lista apenas as **subpastas imediatas** da
  pasta-base que contenham `.rec` ou `Pista *.wav`; não há renomear projetos
  pelo painel nem listagem recursiva (use o Explorer/REFRESH); apagar move a
  pasta do projeto para `<pasta-base>/Backups/`. Um projeto solto na própria
  pasta-base não é listado.
- A gravação fica em RAM até o STOP/REC (o WAV é escrito ao finalizar); não há
  gravação contínua em disco, então um travamento durante a gravação perde o
  trecho ainda não finalizado.
- Sem loop, automação, medidores por pista L/R separados, pan law configurável
  ou compensação de latência de monitoração. O punch-in/punch-out é global
  (mesmos pontos para todas as pistas armadas) e usa camadas próprias por take
  (`Pista N camada K.wav`) com a camada mais alta vencendo por clipe; no modo
  de clipes (Solo) as camadas aparecem empilhadas, sem arquivos `.punch`
  separados.
- Sem instalador/assinatura de código; o executável tem ícone próprio (carretel laranja, `assets/icon/tr256.ico`, também definido como ícone da janela via `assets/icon/tr256icon.png`).
- Limite de ~93 minutos por pista (16 384 chunks de 16 384 amostras) e de 2
  canais de entrada/saída pelo dispositivo.
- A licença do JUCE (AGPLv3 ou comercial) e os termos do ASIO SDK da Steinberg
  se aplicam à distribuição do executável.
