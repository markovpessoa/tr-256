# Seis — Gravador de fita multipista de 6 pistas

Gravador multipista **C++17 + JUCE 9 + CMake** para Windows, baseado no
funcionamento do gravador de fita **Tape Recorder (TC-510-2)** (captura crua não
destrutiva, cadeia de processamento em tempo real, projeto `.rec` em JSON,
seleção de dispositivo com ASIO) e com a interface do painel
`gravador-6-pistas-v3.html`: mesa de 6 canais + master, deck com carretéis,
VUs, contador, waveform, transporte e retorno de reverb.

![Interface do Seis](preview.png)

A interface usa um **skin 3D** gerado no **Blender** (`export_ui/background_completo.png`, 1820×1080, embutido **sem recorte** em `assets/ui3d/faceplate.png`): o painel 3D renderizado é a base visual — os pixels RGB são **idênticos** aos da imagem original — e o JUCE desenha por cima apenas as partes vivas: traços curtos cinza na borda dos knobs (posições vindas do `export_ui/areas_clique.svg`), cap 3D do fader (`export_ui/Fader/Fader_0162.png`, já exportado com alfa) sobre os trilhos escuros do render, agulhas dos VUs, dígitos do contador, os 139 quadros do tape (`export_ui/Tape/Tape_0001..0139.png`, animação dos carretéis), os bitmaps de estado dos botões de transporte (`export_ui/<BOTÃO>/*.png`, alinhados pixel a pixel conforme `coordenadas_imagens.txt` e medição do fundo), medidores de LED, arme/M/S, nomes/entrada e a waveform. Os controles da barra superior (projeto/status, metrônomo, MONITOR/PROJECT/EXPORT/AUDIO) ficam em vetor (Rubik) **sobrepostos à barra de título já renderizada** (`top-bar`, à direita de “Multitrack Tape Recorder”), sem faixa extra acima da imagem; o desenho usa reamostragem de alta qualidade quando a janela é redimensionada.

---

## O que já funciona

### Mesa de mixagem (6 pistas + master)

Cada pista tem:

- **Nome editável** (duplo clique no nome, até 18 caracteres; aplicado em
  maiúsculas; número e nome da pista em **laranja**) e **badge de fonte de
  entrada** (`IN1`, `IN2`, `IN1+2`, `PIANO`) — clique
  para alternar de qual entrada do dispositivo (ou do piano virtual) a pista grava.
- **ENTRADA**: trim de 0 a +24 dB (0,5 = 0 dB). Como no Tape Recorder, o ganho
  **não** é impresso no WAV cru; vale para monitoração e exportação.
- **HI-PASS** de 20 a 300 Hz (no mínimo = desligado).
- **EQ de 3 bandas**: Agudos (shelving 6 kHz), Médios (sino 1 kHz) e Graves
  (shelving 120 Hz), de −12 a +12 dB (0,5 = 0 dB).
- **COMPRESSOR**: knob **QUANTIDADE** (0 = sem compressão, 1 = limiar −40 dB),
  ratio fixo 4:1, ataque de 5 ms, release de 250 ms e makeup automático; os
  quatro LEDs mostram a redução de ganho (0,5 / 1,5 / 3 / 6 dB).
- **ENVIOS**: **REVERB** (envio pós-fader para o barramento global) e **PAN**
  (equal-power em pista mono; balanço em pista estéreo).
- **GRAVAR**, **MUDO** e **SOLO** são botões quadrados pequenos (22 × 22 px)
  numa coluna à direita do fader: bolinha coral para **GRAVAR** (arma a pista;
  preenchida quando armada), **M** azul para **MUDO** e **S** laranja para
  **SOLO**.
- **Knobs 3D**: os oito knobs da pista são renderizados no painel Blender em
  zigue-zague (INPUT, HPF, HIGH, MID, LOW, COMP, REVERB e PAN, com as legendas
  em inglês já assadas no render). Sobre cada knob, o JUCE desenha somente um
  **traço curto cinza** (`#aeb4c3`) apenas na borda externa do knob (sem ir até
  o centro) que gira conforme o valor; arrastar para cima/baixo (140 px = faixa
  completa), roda do mouse e
  duplo clique (reset) continuam funcionando. Os **LEDs de GR** (4 pontos) ficam
  entre o knob PAN e o topo do fader.
- **Nome/entrada**: o nome editável (até 18 caracteres, maiúsculas) e o badge
  `IN1`/`IN2`/`IN1+2`/`PIANO` aparecem dentro da janela preta superior de cada
  canal (duplo clique renomeia; clique no badge alterna a fonte; botão direito
  abre o menu de contexto).
- **Fader**: cap 3D renderizado (`export_ui/Fader/Fader_0162.png`, 51 × 73 px,
  já exportado com transparência/alfa) deslizando sobre o trilho escuro assado
  no painel, sem overlay por cima do cap; o componente é centralizado na
  coluna de pixels exata de cada trilho (mapeamento novo do SVG/render) e o
  curso vertical acompanha o trilho (canais e master 698..899 px lógicos).
  0,7 ≈ unidade, 1,0 = +6 dB. Ao
  lado esquerdo do trilho fica o **medidor de LED** de 16 segmentos em
  **laranja** (segmentos apagados em laranja escuro; os dois últimos acesos
  em laranja mais claro), com pico pós-cadeia da pista. Os dois medidores do
  master usam o mesmo esquema laranja.

Master:

- A coluna central do painel 3D traz o **Reverb** no topo (LEVEL, TIME,
  PRE-DELAY, TONE — 171 × 211 px lógicos, knobs assados com ponteiros
  traços cinza na borda) e abaixo o **Master** (171 × 656 px) com EQ de 3 bandas (HIGH, MID,
  LOW), compressor (COMP), saturação (SAT), fader master e dois medidores de
  LED à esquerda do trilho. O compressor do master continua tendo **Limiar**
  (0 a −40 dB) e o makeup salvo no projeto (0 a +12 dB) continua sendo
  aplicado, mas o antigo knob virtual **GAIN** foi **removido da interface**
  (o espaço abaixo de COMP ficou limpo, como no render); os LEDs de GR do
  master ficam entre SAT e o topo do fader. O **limiter** é fixo em −0,1 dBFS
  (ataque instantâneo, release de 80 ms).

Retorno do reverb (global): **NÍVEL** (`LEVEL`), **TEMPO** (`TIME`, tamanho),
**PRÉ-DELAY** (`PRE-DELAY`, 0 a 80 ms no sinal wet) e **TOM** (`TONE`, 0 escuro
a 1 brilhante; damping do Freeverb), no painel **em cima do master**.

### Deck e transporte

- **Carretéis animados** no tape 3D: os 139 quadros exportados
  (`export_ui/Tape/Tape_0001.png`..`Tape_0139.png`, 628 × 391 px lógicos cada,
  embutidos como recursos RCDATA do executável) são desenhados na janela do
  tape em PLAY/REC (~200°/s, 1,8 s por volta) e acompanham REW/FFW com
  aceleração/desaceleração suaves. Como o carretel tem 3 janelas simétricas, o
  loop usa o conjunto completo ou o maior múltiplo de 46 quadros disponível
  (emenda visual contínua); se algum quadro faltar, o tape do fundo permanece
  como fallback.
- **VUs L/R**: as escalas impressas e o texto “VU” vêm do render 3D; o JUCE
  desenha apenas as **agulhas coral** com ballistics (ataque rápido, retorno
  lento), pivotando nos pontos `VU-center-L`/`VU-center-R` do mapeamento novo
  (295 × 203 px lógicos cada).
- **Contador** `MM:SS:CS`: dígitos em **laranja** usando a fonte digital
  embutida **`Digital Display`** (`digital_display/Digital Display.ttf`, copiada
  para `assets/fonts/DigitalDisplay.ttf`), dimensionados para caber e
  centralizados na janela preta do deck renderizada (612 × 147 px lógicos), com
  um leve brilho laranja ao redor dos segmentos; sem legenda.
- **Waveform**: fica na **tela preta de largura total** já embutida na base do
  painel 3D (1698 × 81 px lógicos, abaixo dos canais/master/deck), sem moldura
  própria, com a waveform **verticalmente centralizada no visor** ocupando
  quase toda a altura (64 px dos 81 px do visor) e apenas 4 px de margem
  lateral. Desenho tradicional: envelope simétrico preenchido
  em **laranja**, com contorno fino; sem áudio mostra uma linha central fina
  laranja. Mostra
  **1024 bins** de visão geral (playhead em linha clara) ou o envelope rolante
  de **360 amostras** enquanto grava, amostrado a cada **40 ms** (~25
  atualizações/s, ~14,4 s de histórico):
  - parado/tocando/pausado: visão geral do mix (soma das pistas audíveis com
    seus faders) e linha de playhead; **clique ou arraste na waveform posiciona
    o playhead** (durante o PLAY o arraste faz fade/silencia a reprodução e o
    metrônomo, como o REW/FFW, para não gerar cliques);
  - gravando: envelope rolante do sinal de saída.
  - **Grid de compassos**: o botão **GRID** no canto superior direito do visor
    ativa/desativa um grid minimalista **só de compassos** (4/4 no BPM do
    metrônomo, sem subdivisões de tempos): linhas verticais finas e discretas
    em cinza-claro translúcido, sem rótulos, desenhadas atrás/sobre a visão
    geral na posição temporal exata de cada compasso (ex.: 120 BPM = linhas a
    cada 2 s). Desligado por padrão; acompanha mudanças de BPM e duração da
    linha do tempo; fica oculto no modo rolante da gravação.
- **Transporte**: seis teclas 3D na base do deck — REW, STOP (parar/rewind),
  PLAY (play/pause), **PAUSE** (pausa/retoma), FFW e REC. Cada estado
  (inactive/pressed/active) usa diretamente o bitmap correspondente exportado
  em `export_ui/<BOTÃO>/*.png`, colocado pixel a pixel sobre a tecla renderizada
  (sem realces vetoriais por cima).
  - **REW/FFW** são contínuos enquanto segurados (mouse ou setas), a 10× a
    velocidade real, limitados a 0 e ao fim da linha do tempo; ignorados
    durante a gravação. Durante o PLAY, segurar REW/FFW **silencia suavemente**
    a reprodução e o metrônomo (fade de 6 ms; os saltos do playhead ficam
    inaudíveis) e, ao soltar, o áudio volta com fade-in na nova posição; o
    clique mecânico das teclas continua soando como retorno tátil.
  - **STOP** para e volta o contador para 0.
  - **PLAY** alterna play/pause; **PAUSE** pausa quando tocando e retoma quando
    pausado; PLAY para automaticamente no fim da linha do tempo (ou no OUT
    quando há trim).
  - **REC** inicia/termina a gravação (precisa de ao menos uma pista armada) e
    finaliza e salva as pistas gravadas.
- **GRID / IN / OUT / PUNCH IN / PUNCH OUT**: botões compactos (18 px de
  altura) no **canto superior direito da tela da waveform** — `GRID` ativa o
  grid minimalista de compassos, `IN`/`OUT` marcam o trim, `PUNCH IN`/`PUNCH OUT`
  armam os pontos de punch; os marcadores são desenhados sobre a waveform.

### IN / OUT (trim) e Punch-in / Punch-out

- **IN / OUT**: botões no canto superior direito da waveform marcam o início e o
  fim audíveis no ponto atual do playhead (precisam de linha do tempo com áudio;
  não durante gravação/exportação; intervalo mínimo de 20 ms). Os marcadores
  aparecem na waveform como linhas **coral** com bandeirinhas e rótulos
  `IN`/`OUT`; as áreas fora do intervalo ficam escurecidas. Durante o PLAY, o
  playhead começa no **IN** (se estiver antes ou depois do OUT) e para no
  **OUT**; clicar/arrastar na waveform ou fazer scrub com o transporte rodando
  fica limitado ao intervalo (parado é possível posicionar livremente para
  marcar). O **EXPORTAR** renderiza somente o intervalo IN..OUT (com fades de
  5 ms nas bordas) — os WAVs crus nunca são cortados. Os valores
  (`trimStart`/`trimEnd`, em segundos; `0` = início/fim da linha do tempo)
  ficam no `.rec` e são aplicados ao abrir o projeto.
- **PUNCH-IN**: o botão **PUNCH IN** (canto superior direito da waveform)
  arma/desarma um marcador de punch-in no ponto atual do playhead (linha e
  bandeira **laranja** com rótulo `PUNCH IN` na waveform; só funciona com áudio
  na linha do tempo). Com o PUNCH IN armado e ao menos uma pista armada,
  pressionar **REC** (ou `R`) inicia a gravação em **pré-roll**: o transporte
  começa a tocar do playhead atual com as pistas existentes (inclusive as
  armadas, que tocam o áudio antigo) e a captura crua das pistas armadas só
  começa **exatamente no ponto de punch-in**, de forma precisa em amostras. Se
  o playhead já estiver no/depois do ponto, a captura começa na hora. O status
  mostra `Punch pre-roll...` (verde) durante o pré-roll e `Recording` (coral)
  quando a captura começa; a waveform sai da visão geral e entra no modo
  rolante nesse momento. A captura é **em camadas (não destrutiva)**: o áudio
  existente embaixo do trecho capturado é mantido e a entrada nova é somada
  por cima, de modo que o antigo continua tocando junto com o novo (e os dois
  entram na mixagem/exportação). Parar com REC/STOP antes de alcançar o punch
  não grava nem reescreve nenhum WAV. Sem punch-out, depois do ponto de
  punch-in a captura em camadas continua até parar (o trecho anterior ao punch
  e o trecho depois da parada permanecem intactos), e o WAV antigo é copiado
  para `Backups/` antes de o novo WAV em camadas ser salvo.
- **PUNCH-OUT**: o botão **PUNCH OUT** arma/desarma um marcador de punch-out no
  ponto atual do playhead (linha e bandeira **laranja** com rótulo `PUNCH OUT`,
  apontando para a esquerda; também exige áudio na linha do tempo). Pode ser
  usado junto com o PUNCH IN ou sozinho (nesse caso a captura começa na hora,
  no playhead atual). Com pelo menos uma pista armada, ao atingir o ponto de
  punch-out a captura é encerrada **exatamente na amostra do marcador**, as
  pistas armadas voltam a tocar o áudio existente (já com a camada nova somada
  até o punch-out) e o transporte continua em **PLAY** (status
  `Punch-out - Playing` em laranja; depois `Track saved`). As pistas gravadas
  são salvas automaticamente e o WAV anterior vai para `Backups/`. O punch-out
  precisa ficar depois do punch-in/playhead; caso
  contrário o REC é recusado com aviso. Os marcadores PUNCH IN e PUNCH OUT
  continuam armados até serem desligados ou até trocar de projeto.

### Clipes de overdub (Solo)

- Cada gravação/overdub concluído em uma pista armada gera um **clipe** próprio
  correspondente ao trecho efetivamente capturado (sem o pré-roll do punch-in e
  terminando exatamente no punch-out, quando houver). Se a pista já tinha áudio,
  o áudio anterior vira um clipe base que é dividido/aparado nas bordas do novo
  trecho gravado, mantendo a lista de clipes ordenada e sem sobreposição.
- Pressionar o botão **S** (**SOLO**) de uma pista ativa o **modo de clipes** no
  visor de waveform: os clipes da(s) pista(s) em solo aparecem como
  **retângulos de cantos arredondados** na posição temporal exata (preenchimento
  translúcido + contorno na cor da pista e nome da pista no canto). Se mais de
  uma pista estiver em solo, as pistas aparecem em faixas empilhadas no visor.
  Desligar o solo remove a visualização de clipes.
- **Arrastar as laterais** de um clipe (perto da borda esquerda/direita; o
  cursor vira ↔) aumenta ou diminui o clipe: arrastar para dentro retira
  partes indesejadas e arrastar de volta para fora **restaura o áudio** até o
  limite original do clipe (duração mínima de ~20 ms). A edição é **não
  destrutiva**: o áudio original permanece na pista e apenas os limites do
  clipe controlam o que toca/exporta/aparece nos picos; o WAV não é alterado ao
  editar clipes. Os limites atuais e o intervalo original (`fullStart`/`fullEnd`)
  ficam no `.rec` (`"clips": [{"start":..., "end":..., "fullStart":..., "fullEnd":...}]`,
  salvos imediatamente a cada ajuste). A linha do tempo global não muda; o
  trecho fora dos clipes fica em silêncio e pode ser restaurado arrastando a
  lateral de volta (um clipe não ultrapassa seu intervalo original nem o áudio
  sobrescrito por uma gravação posterior).
- **Deletar clipe**: no modo de clipes (Solo), clique num clipe para selecioná-lo
  (contorno mais grosso) e pressione **Delete** ou **Backspace**, ou clique com
  o **botão direito** sobre o clipe e escolha **Delete clip** no menu de
  contexto. O clipe é removido da pista (o áudio bruto continua guardado na
  pista, mas a região deixa de tocar/exportar e some dos picos), o `.rec` é
  salvo imediatamente e o WAV não é alterado; apagar todos os clipes deixa a
  pista em silêncio. A **monitoração ao vivo** das pistas armadas (MONITOR)
  não depende de clipes: o sinal de entrada continua passando mesmo em pistas
  vazias/nunca gravadas; os clipes controlam apenas o áudio já gravado.
- Os clipes são recriados ao abrir o projeto; projetos antigos sem `"clips"`
  ganham um clipe base `0..duração` automaticamente. A edição de bordas fica
  desabilitada durante REC/exportação/salvamento.
- **Sons de clique** dos botões (`click-press.wav` / `click-release.wav`
  embutidos) misturados após o limiter com **atenuação de 6 dB** (ganho 0,5×)
  em relação aos arquivos originais, para ficarem mais discretos; não entram na
  gravação nem no export.
- **Status** agora aparece na área de mensagens da barra superior (ao lado do
  nome do projeto), com a cor do estado: "Tocando" (verde), "Gravando" (coral),
  "Pausado"/"Parado" (cinza), além dos avisos (ex.: "Arme uma pista",
  "Pista N salva", erros e exportação).

### Metrônomo (barra superior)

- **METRÔNOMO** liga/desliga o metrônomo e **− 120 BPM +** ajusta o andamento
  (30 a 300 BPM, números inteiros): clique em **−/+** (1 BPM por clique),
  **arraste** o número para cima/baixo (2,4 px por BPM; Shift = ajuste fino de
  0,5 BPM), use a **roda do mouse** sobre o controle (±2 BPM; Shift ±1) ou
  **duplo clique** no número para voltar a 120 BPM.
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

- Cada pista é uma faixa estéreo independente (`Pista 1.wav` … `Pista 6.wav`,
  **WAV 24-bit estéreo** na taxa do dispositivo).
- A gravação é **não destrutiva**: o WAV cru guarda a entrada selecionada da
  pista, antes de trim, hi-pass, EQ, compressor, pan, fader e reverb.
- **Overdub**: com o transporte rodando (ou parado em qualquer posição), as
  pistas **armadas** gravam ao vivo a partir do playhead e as **demais tocam**
  suas faixas já gravadas através de suas cadeias — dá para gravar uma pista
  ouvindo as outras.
- **REC normal (sem punch armado)** sobrescreve a partir do playhead, como
  fita: o trecho anterior ao ponto de início e o que estiver depois do ponto de
  parada são preservados na pista, e o WAV anterior é copiado para `Backups/`
  antes de o novo ser salvo.
- **Punch-in/punch-out em camadas (não destrutivo)**: quando o REC é iniciado
  com **PUNCH IN** e/ou **PUNCH OUT** armados, o áudio existente embaixo do
  trecho capturado **não é apagado**. A captura lê o áudio atual da pista (já
  respeitando os clipes) e **soma** a entrada ao vivo por cima; o áudio antigo
  continua tocando e o resultado misturado (antigo + novo) é o que toca,
  aparece na waveform e é exportado. Com **MONITOR** desligado, o áudio
  existente continua audível durante o punch e apenas a entrada ao vivo fica
  muda na monitoração — a soma antigo + novo ainda é gravada. O WAV salvo passa
  a conter essa mistura em camadas (o WAV anterior continua indo para
  `Backups/`). Se a entrada durante o punch for silenciosa, o áudio antigo
  permanece inalterado (somar zero não muda as amostras).
- Fontes por pista: `IN1` (mono, entrada 1), `IN2` (mono, entrada 2),
  `IN1+2` (estéreo) ou `PIANO` (piano virtual estéreo alimentado pelo
  controlador MIDI — veja abaixo). Por padrão as pistas alternam `IN1`/`IN2`,
  permitindo gravar duas fontes mono simultaneamente (ex.: pistas 1 e 2
  armadas). No `.rec`, `inputSource` vale `0`=IN1, `1`=IN2, `2`=IN1+2,
  `3`=PIANO; valores antigos 0–2 continuam compatíveis.
- Gravação em RAM em blocos de 16 384 amostras (o callback de áudio nunca
  aloca nem toca no disco); ao parar, um **thread de fundo** grava os WAVs
  (`Pista N.wav.tmp` → troca atômica) e o `.rec` é atualizado com as durações.
- O contador/limite da linha do tempo é a maior duração entre as pistas (e a
  posição corrente enquanto grava).

### Piano virtual (controlador MIDI USB → áudio)

- O Seis traz um **piano polifônico simples embutido** (`VirtualPiano.h/.cpp`),
  baseado em `juce::Synthesiser` com 20 vozes e síntese aditiva própria
  (parciais harmônicos com decaimento natural por parcial, resposta à
  velocidade, ataque curto e release rápido). Não usa VST3/AU/CLAP, SF2/SFZ,
  samples externos nem plugins: o instrumento é uma **fonte de áudio interna**.
- A entrada é um **controlador MIDI USB** aberto via `juce::MidiInput` (MIDI 1.0
  comum: Note On/Off com velocity, sustain pedal CC64, All Notes Off/All Sound
  Off; qualquer canal 1–16). As mensagens entram por `MidiMessageCollector` e
  são drenadas por bloco no callback de áudio, sem locks/alocações de disco ou
  rede no caminho de tempo real.
- **AUDIO** ganhou a seção **MIDI INPUT**: seletor `Off` + dispositivos de
  entrada MIDI disponíveis, botão **REFRESH** (re-escaneia portas e tenta
  reabrir a selecionada), linha de status (`MIDI: <nome>`, `MIDI: off`,
  `MIDI: no input device found`, `MIDI: not connected - <nome>` etc.) e um ponto
  que fica **verde** quando mensagens MIDI estão chegando. Ao iniciar sem
  escolha salva, o app abre automaticamente a primeira entrada MIDI disponível;
  a escolha (inclusive `Off`) fica salva em `%APPDATA%\Seis\audio-device.xml`
  (`midiInputEnabled`, `midiInputIdentifier`, `midiInputName`). A lista também
  se atualiza enquanto a janela está aberta (conectar/desconectar controlador).
- Para usar: clique no badge da pista até aparecer **`PIANO`**, arme a pista
  (**GRAVAR**) e toque o controlador — o piano é monitorado ao vivo (com
  **MONITOR** ligado) e gravado como **áudio PCM cru** normalmente. Como o
  instrumento é renderizado em um buffer estéreo antes do loop das pistas,
  monitoração, gravação, punch-in/out, overdub, clipes, knobs/faders, reverb,
  exportação e backups funcionam sem nenhum caminho especial; o fluxo também
  funciona quando o dispositivo de áudio não tem canais de entrada
  (`hasInput == false`).
- O piano é **global**: se mais de uma pista armada estiver com fonte `PIANO`,
  todas recebem/gravam o mesmo sinal do instrumento (não há separação de
  vozes por pista). Com `MONITOR` desligado, o piano continua sendo gravado nas
  pistas armadas com fonte `PIANO`, mas não é monitorado ao vivo.

### Projeto e arquivos

- Pasta de projeto (padrão `Documentos/Seis/Meu Projeto`, lembrada em
  `%APPDATA%\Seis\last-project.txt`):
  - `Pista 1.wav` … `Pista 6.wav` — capturas cruas 24-bit estéreo;
  - `<nome da pasta>.rec` — projeto JSON (formato `SeisProject`, schema 1) com
    nome, taxa, parâmetros de todas as pistas (knobs/pan/fader/mute/solo/fonte),
    clipes de overdub (`clips`), master, reverb, metrônomo e durações. Autosave ~0,8 s após cada alteração e
    ao sair;
  - `Mix/<projeto> (mix).wav` — exportações;
  - `Backups/` — cópias de segurança automáticas:
    - `Pista N anterior <data-hora>.wav` — versão anterior da pista, copiada
      **antes** de qualquer regravação/overdub substituir o `Pista N.wav` (se a
      cópia falhar, a gravação é abortada e o WAV antigo fica intacto);
    - `Pista N limpa <data-hora>.wav` — WAV movido para cá pelo **Limpar pista**
      (nada é apagado de fato);
    - `<projeto> (anterior).rec` — cópia rolante da versão anterior do `.rec`,
      atualizada a cada salvamento; se o `.rec` principal estiver corrompido ou
      ilegível, ele é restaurado automaticamente dessa cópia ao abrir o projeto.
- **PROJETO** (barra superior) escolhe outra pasta; se não houver `.rec`, um
  projeto novo é criado e eventuais `Pista N.wav` existentes são adotados.
- Menu de contexto no **nome da pista** (botão direito):
  - **Importar WAV para esta pista…** — carrega qualquer WAV, converte para
    estéreo e reamostra por interpolação linear para a taxa do dispositivo;
  - **Limpar pista** — com confirmação, move o `Pista N.wav` para `Backups/`
    (recuperável manualmente) e esvazia a pista no projeto.

### Exportação (mixdown)

- **EXPORT** renderiza a linha do tempo (ou somente o intervalo **IN..OUT**,
  quando o trim está marcado) com todas as pistas audíveis, mute/solo, cadeias
  de pista, reverb, EQ/compressor/saturação/fader/limiter do master) em
  `Mix/<projeto> (mix).wav`, **24-bit estéreo**, na taxa do dispositivo, em
  thread própria, com progresso no botão e fades de 5 ms nas pontas. Os WAVs
  crus nunca são alterados. Nomes existentes recebem sufixo numérico
  (`(mix) 2.wav` etc.).

### Áudio, dispositivo e monitoração

- **ÁUDIO** abre a janela de configurações (driver, dispositivo, canais de
  entrada/saída, sample rate, buffer e, na seção inferior **MIDI INPUT**,
  o seletor/status/REFRESH do controlador MIDI usado pela fonte `PIANO`).
  Drivers compilados: **ASIO** (`JUCE_ASIO=1`), WASAPI e DirectSound; **ASIO é
  o preferido** quando há driver instalado. Configuração (inclusive a escolha
  de MIDI) salva em `%APPDATA%\Seis\audio-device.xml`.
- Até 2 entradas e 2 saídas; com apenas 1 entrada o sinal é duplicado. Ao mudar
  o sample rate do dispositivo, as pistas carregadas são reamostradas para a
  nova taxa.
- **MONITOR** (barra superior, ligado por padrão) liga/desliga a monitoração das
  entradas ao vivo; gravação crua, playback e export continuam normais.
- O playback ao vivo do mix passa pelo mesmo `MixProcessor` usado no export
  (cadeia idêntica), com fades de 5 ms ao iniciar.

### Atalhos de teclado (janela principal)

- **Espaço** — play/pause; durante a gravação, finaliza a gravação.
- **R** — inicia/encerra a gravação (precisa de pista armada).
- **← / →** — REW/FFW contínuos enquanto segurados (10×; silenciam a reprodução
  durante o PLAY com fade); ignorados durante a gravação.
- Atalhos são ignorados enquanto o nome de uma pista está sendo editado.

### Interface

- **Todos os textos visíveis da interface estão em inglês** (barra superior:
  `PROJECT`, `EXPORT`, `AUDIO`, `METRONOME`, `MONITOR`, `READY`, `PLAYING`,
  `RECORDING`, `PAUSED`, `STOPPED`, status e diálogos; título da janela
  `Seis - 6-track tape recorder`; seção `REVERB RETURN`; tooltips; janela
  `AUDIO SETTINGS`). Os nomes padrão de projeto e pistas também são em inglês
  (`My Project`; `Guitar`, `Vocals`, `Bass`, `Drums`, `Keys`, `Extra`). Nomes
  de arquivos/pastas do projeto continuam os mesmos para compatibilidade
  (`Pista N.wav`, `Backups/`, `Mix/`, `.rec`).
- Canvas lógico fixo de **1820 × 1080**: a imagem de fundo 3D completa do
  Blender (`export_ui/background_completo.png`, embutida sem recorte em
  `assets/ui3d/faceplate.png`), sem faixa extra acima da imagem. A tela preta
  full-width da waveform já faz parte da base do painel 3D (1698 × 81 px
  lógicos); a barra de comandos fica sobreposta à barra de título renderizada
  (`top-bar`, à direita de “Multitrack Tape Recorder”). A janela trava a
  proporção **1820:1080** e escala o fundo uniformemente, então a imagem
  preenche a janela inteira sem cortes nem distorção.
- Janela: abre em ~**1456×864** de conteúdo (escala 0,8; proporção exata do
  fundo), limitada à área útil da tela.
- `Seis.exe --render-preview saida.png [largura altura]` gera a prévia
  off-screen (usada para QA visual e para o `preview.png`).
- `Seis.exe --project-folder "D:\pasta\do\projeto"` abre uma pasta de projeto
  específica apenas nesta sessão, sem alterar o último projeto lembrado (útil
  para testes isolados ou uso portátil).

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
& ".\build\windows-vs2026\bin\Seis.exe"
```

- Prévia sem abrir janela:
  `& ".\build\windows-vs2026\bin\Seis.exe" --render-preview preview.png 1820 1080`
- Autoteste do metrônomo (gera `metronome-selftest.txt` com os tempos
  encontrados e a grade esperada, sem precisar de dispositivo de áudio):
  `& ".\build\windows-vs2026\bin\Seis.exe" --metronome-selftest`
- Build de Debug: `& $cmake --build --preset windows-vs2026-debug`.

---

## Como usar (fluxo típico)

1. Conecte a interface, abra o **Seis**. O app reabre a última pasta de projeto
   (ou `Documentos/Seis/Meu Projeto`) e restaura as pistas.
2. Confira o dispositivo em **ÁUDIO**. No exemplo desta máquina: ASIO,
   Universal Audio Volt, 44,1 kHz, 512 spf.
3. Para gravar a primeira pista: clique em **GRAVAR** na pista desejada
   (o botão acende em coral) e ajuste a fonte no badge ao lado do nome
   (`IN1`/`IN2`/`IN1+2`/`PIANO`). Pressione **REC** (ou `R`). Ajuste **ENTRADA**
   para ouvir o nível de monitoração; os LEDs da pista e os VUs mostram a saída.
   Pressione **STOP** ou **REC**/`R` para finalizar (o WAV é salvo em seguida).
   Para tocar/gravar pelo controlador MIDI USB, escolha `PIANO` no badge,
   confira o dispositivo em **AUDIO → MIDI INPUT** (ou deixe no automático) e
   toque as teclas: o áudio do piano é monitorado e gravado como qualquer
   outra entrada.
4. Para overdub: deixe a nova pista armada e pressione **PLAY** (ou `R` a partir
   da posição desejada). As outras pistas tocam e a pista armada grava ao vivo
   no ponto do playhead. Use o clique na waveform ou REW/FFW para posicionar.
5. Ajuste a mixagem pelos knobs/faders; tudo é aplicado ao vivo e salvo no
   `.rec`. **MUDO**/**SOLO** ajudam a isolar pistas.
6. **EXPORTAR** gera `Mix/<projeto> (mix).wav`. Para apagar/importar áudio de uma
   pista, clique com o **botão direito** no nome dela.

> Com **MONITOR** ligado e caixas abertas pode haver realimentação; use fones ou
> baixe o fader master.

### Formato do `.rec` (exemplo resumido)

```json
{
  "format": "SeisProject",
  "schemaVersion": 1,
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
  "tracks": [
    { "index": 1, "name": "VIOLÃO", "file": "Pista 1.wav",
      "sampleRate": 44100.0, "bitDepth": 24, "channels": 2,
      "durationSeconds": 4.0,
      "clips": [ { "start": 0.0, "end": 4.0, "fullStart": 0.0, "fullEnd": 4.0 } ],
      "parameters": { "inputGain": 0.5, "highPass": 0.0,
                      "eqHigh": 0.5, "eqMid": 0.5, "eqLow": 0.5,
                      "compAmount": 0.3, "reverbSend": 0.2, "pan": 0.5,
                      "fader": 0.7, "mute": false, "solo": false,
                      "inputSource": 0 } }
  ]
}
```

Valores são as posições normalizadas dos controles (0..1); o mapeamento para
ganho/dB/Hz está em `Source/Audio/MixSettings.h`. Em `inputSource`,
`0`=IN1, `1`=IN2, `2`=IN1+2 (estéreo) e `3`=PIANO (piano virtual MIDI).

---

## Estrutura do código

```
CMakeLists.txt / CMakePresets.json   build JUCE + BinaryData (fontes Rubik, cliques, ícone e arte 3D)
assets/
  fonts/Rubik-{Regular,Medium,SemiBold}.ttf   embutidas via BinaryData
  fonts/DigitalDisplay.ttf            fonte digital do contador (de digital_display/, embutida via BinaryData)
  transport-sounds/click-{press,release}.wav  embutidos via BinaryData
  icon/seisicon.png                   ícone do app (256x256, embutido via BinaryData e usado na janela)
  icon/seis.ico                       ícone multi-resolução (16..256) embutido no executável via Seis.rc
  icon/seisicon-1024.png              fonte rasterizada do ícone (1024x1024, carretel laranja sobre tile escuro)
  icon/Seis.rc                        recurso Windows IDI_SEIS_ICON do executável/Explorer
  ui3d/faceplate.png                 fundo 3D completo do Blender (1820x1080, sem recorte)
  ui3d/fader.png                     cap 3D do fader (51x73, de export_ui/Fader/Fader_0162.png com alfa)
  ui3d/tape/Tape_0001..0139.png      139 quadros da animação dos carretéis (628x391, embutidos como RCDATA)
  ui3d/{rew,stop,play,pause,ffw,rec}_{inactive,pressed,active}.png  estados das teclas 3D
export_ui/                            export do Blender atualizado (background_completo.png 1820x1080, coordenadas_imagens.txt, areas_clique.svg, Fader/, Tape/, estados dos botões)
gravador-6-pistas-v3.html            referência visual original
preview.png                          prévia renderizada pelo próprio app
Source/
  Main.cpp                           JUCEApplication, janela com proporção travada, --render-preview, --metronome-selftest, --piano-selftest
  MainComponent.h/.cpp               Stage 1820x1080, timer 60 Hz, projeto, autosave, comandos, atalhos, IN/OUT/PUNCH IN/PUNCH OUT, clipes/Solo
  AppInfo.h
  Audio/
    MixSettings.h                    structs normalizados + mapeamentos (trim, fader, dB, Hz...)
    Parameters.h                     Parameters/TrackParameters com std::atomic (UI -> áudio)
    MixProcessor.h/.cpp              6 channel strips + reverb + master (EQ, comp, saturação, limiter)
    Metronome.h/.cpp                 metrônomo: agendamento por amostra na linha do tempo + clique sintetizado
    Clip.h                           TrackClip (região de overdub em segundos)
    TrackAudio.h/.cpp                buffer em chunks (16 384), leitura/escrita RT, resample, WAV load, picos, clearRange
    VirtualPiano.h/.cpp              piano polifônico embutido (juce::Synthesiser + vozes aditivas, 20 vozes, sustain CC64, sem samples/plugins)
    AudioEngine.h/.cpp               dispositivo (ASIO/WASAPI/DS), callback RT, MIDI In (MidiInput/MidiMessageCollector) e fonte PIANO, transporte, range IN/OUT, punch-in pré-roll e punch-out por amostra, captura, clip trim/save, save em thread
    Exporter.h/.cpp                  MixdownExporter: render offline pelo mesmo MixProcessor (respeita IN/OUT)
    ProjectState.h/.cpp              leitura/escrita do .rec (SeisProject, trimStart/trimEnd e clips)
    Transport.h
  UI/
    Theme.h/.cpp                     paleta, Rubik embutida, textos e painéis
    Skin3D.h/.cpp                    projeção câmera→canvas, regiões do layout 3D e carga das imagens embutidas (faceplate, cap, botões)
    Widgets.h/.cpp                   Knob/Fader com skin 3D (ponteiro/cap), LedMeter, GrLeds, MarkerButton, MiniToggleButton, InlineName, InputBadge
    TrackStrip.h/.cpp                overlay da pista sobre a coluna 3D (8 knobs em zigue-zague, fader, medidor, M/S/rec, nome/entrada)
    MasterStrip.h/.cpp               overlay do master 3D (HIGH/MID/LOW/COMP/SAT, fader, 2 medidores, GR; sem knob GAIN)
    ReverbPanel.h/.cpp               overlay do reverb 3D (LEVEL/TIME/PRE-DELAY/TONE)
    DeckPanel.h/.cpp                 ReelPanel (quadros Tape_XXXX.png), VuPanel (agulha), CounterPanel (dígitos), TransportButton 3D (REW/STOP/PLAY/PAUSE/FFW/REC)
    WaveformPanel.h/.cpp             tela preta full-width do painel 3D (1698x81) com waveform, grid de compassos, faixas de clipes no Solo (arrastar laterais), marcadores e botões GRID/IN/OUT/PUNCH IN/PUNCH OUT no canto superior direito
    Toolbar.h/.cpp                   barra de comandos sobreposta à top-bar do render (projeto, status, METRÔNOMO + volume + LEDs de tempo + BPM, MONITOR/PROJETO/EXPORTAR/ÁUDIO)
    LookAndFeel.h/.cpp               cores dos widgets JUCE (menus, editores, janela de áudio)
    AudioSettingsWindow.h/.cpp       AudioDeviceSelectorComponent + seletor/status/REFRESH de entrada MIDI (piano virtual) em janela própria
```

### Caminho de áudio em tempo real

```
controlador MIDI USB → juce::MidiInput → MidiMessageCollector
   → VirtualPiano (juce::Synthesiser, 20 vozes) → synthBuffer estéreo
entradas do dispositivo (até 2)
   └─ pistas armadas: fonte IN1/IN2/IN1+2 ou PIANO (synthBuffer)
                                          → cópia crua para o buffer da pista (gravação)
                                          → channel strip (trim → HP → EQ → comp → pan → fader → envio)
   └─ demais pistas (tocando/gravando): buffer da pista no playhead → channel strip
todas as pistas → soma no bus master + retorno do reverb (Freeverb com pré-delay e retorno)
→ EQ master → compressor master → saturação → fader master → limiter −0,1 dBFS
→ fades de 5 ms (início de play/rec) → mistura dos cliques (não gravados/exportados) → saída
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
- **Configurações de áudio**: janela abre com ASIO/Universal Audio Volt,
  canais, sample rate, buffer, Test, Control Panel e Reset Device; fechar volta
  o foco à janela principal. `audio-device.xml` e `last-project.txt` são
  gravados em `%APPDATA%\Seis`.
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
  `.rec`. O faceplate vem de `export_ui/background_completo.png` (render 3D do
  Blender, 1820×1080) embutido inteiro em `assets/ui3d/faceplate.png` (sem
  recorte) e os overlays são posicionados pelo mapeamento novo
  (`areas_clique.svg`, `coordenadas_imagens.txt` e medição dos pixels do
  fundo); a barra de comandos fica dentro da `top-bar` renderizada, o master
  não tem knob GAIN e os carretéis usam os 139 quadros `Tape_XXXX.png`.
- **IN/OUT + Punch-in (verificado em pasta temporária isolada)**: com uma
  pista de 4 s, IN e OUT marcaram ~0,966 s e ~1,964 s no `.rec`; o PLAY a partir
  do OUT voltou ao IN, tocou dentro do intervalo e parou sozinho no OUT; a
  exportação gerou um WAV de ~0,999 s (só o intervalo IN..OUT). Com uma pista
  de 6 s, o PUNCH foi armado em ~2,95 s: um REC de pré-roll cancelado antes do
  punch não alterou o WAV nem criou backup; no punch completo (pré-roll de
  ~1,5 s até ~2,95 s + ~0,5 s de captura), o trecho anterior ao punch e a cauda
  ficaram intactos, com duração 6,0 s e o WAV anterior copiado para
  `Backups/`. Com punch-in em 2,0 s e punch-out
  em 5,0 s numa pista de 10 s (REC a partir de 0,5 s), o status passou por
  `Punch pre-roll...`, `Recording`, `Punch-out - Playing` e `Track saved`: a
  captura terminou sozinha em 5,0 s, o transporte continuou tocando, o WAV
  manteve 10,0 s (24-bit) e o WAV anterior foi copiado para `Backups/`.
- **Punch em camadas (não destrutivo) — verificado ao vivo em pastas temporárias
  isoladas** (ASIO Universal Audio Volt 44,1 kHz / 512):
  - *Entrada silenciosa (`PIANO` sem tocar)*: pista 1 com seno de 440 Hz / 10 s
    (pico 0,35), punch-in em 2,0 s e punch-out em 5,0 s (REC a partir de ~0,5 s).
    O WAV final 24-bit de 10,000 s manteve pico 0,34998 / RMS 0,24748 em
    0..1,9 s, 2,05..4,95 s e 5,05..9,9 s — o trecho capturado **não virou
    silêncio**; durante a captura o LED da pista e os VUs continuaram ativos
    mostrando o áudio antigo; o `.rec` ficou com `inputSource: 3` e clipes
    `[0..2] [2..5] [5..10]`, e `Backups/` guardou o WAV original.
  - *Entrada com piano (notas C4/E4/G4 injetadas temporariamente pelo callback
    MIDI)*: pista 1 com seno de 440 Hz / 10 s (pico 0,10), punch em 2..5 s. No
    trecho 2,05..4,95 s o WAV final ficou com pico 0,5591 / RMS 0,1328 e
    componente de 440 Hz medido em ~0,1004 (original 0,1000), enquanto
    0..1,9 s e 5,05..9,9 s ficaram inalterados (pico 0,1000 / RMS 0,0707 /
    440 Hz ~0,1000): o piano foi **somado por cima** do seno existente sem
    apagá-lo. O injetor temporário foi removido antes do commit e o build final
    foi recompilado e testado (autoteste, preview e testes ao vivo).
  - *Entrada de hardware (`IN1`, interface em silêncio)*: pista 1 com seno de
    440 Hz / 10 s (pico 0,20), punch em 2..5 s; o WAV final manteve pico 0,2000
    / RMS 0,1414 / 440 Hz ~0,2000 nas três regiões (diferença máxima de pico
    0,0001) e clipes `[0..2] [2..5] [5..10]`, confirmando que a fonte de
    hardware também preserva o áudio existente.
- **Clipes de overdub + Solo (verificado em pasta temporária isolada)**: com
  SOLO na pista 1, o visor mostrou o clipe base como retângulo arredondado;
  após um overdub com punch-in em 2,0 s e punch-out em 5,0 s, a pista passou a
  ter três clipes `[0..2] [2..5] [5..10]` no `.rec`; arrastar a borda direita
  do clipe do meio até ~4,35 s encolheu-o para `[2..4.349]` mantendo
  `full 2..5`, e arrastar a mesma borda de volta até 5,0 s restaurou o clipe
  para `[2..5]`. O hash do WAV permaneceu idêntico antes/depois dos dois
  ajustes (corte não destrutivo) e o `.rec` foi atualizado a cada arraste.
  Selecionar o clipe do meio e pressionar Delete removeu-o (`.rec` passou a
  `[0..2] [5..10]`, WAV inalterado); o botão direito sobre um clipe abriu o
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
  da pista 1 ciclou `IN1 → IN2 → IN1+2 → PIANO`; a janela **AUDIO** listou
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

## Limitações conhecidas / ideias futuras

- Metrônomo fixo em **4/4** (acento no 1º tempo), sem subdivisões, contagem de
  entrada (count-in) ou sons alternativos.
- O piano virtual é **um só instrumento global** de síntese simples (sem
  samples, SoundFont/SFZ, plugins VST/AU/CLAP, MPE, MIDI 2.0 ou gravação de
  eventos MIDI na timeline): aceita MIDI 1.0 canal comum (Note On/Off com
  velocity, CC64 sustain e All Notes Off), não implementa pitch bend/aftertouch
  nem separa vozes por pista — pistas armadas com fonte `PIANO` compartilham o
  mesmo sinal. O controlador precisa ser MIDI USB/WinMM visível no Windows;
  mudanças de porta são tratadas pelo botão **REFRESH** e pela atualização
  automática da lista com a janela de áudio aberta.

- Não há undo/redo dentro do app: a sobrescrita de uma pista pelo **REC normal
  (sem punch armado)** é destrutiva (uma cópia da versão anterior do WAV fica
  em `Backups/`, que precisa ser restaurada manualmente renomeando de volta
  para `Pista N.wav`). O **punch em camadas** não apaga o áudio existente — a
  entrada nova é somada ao áudio atual (clip-gated) da pista no trecho
  capturado e os dois tocam/exportam juntos —, mas as camadas não ficam
  separadas em arquivos/lanes independentes: depois de salvo, o WAV contém a
  mistura antigo + novo e não há como remover apenas a camada nova sem
  restaurar o WAV anterior de `Backups/`. O corte de clipes é não destrutivo e
  reversível dentro do intervalo original do clipe; os clipes não podem
  crescer além desse intervalo nem sobre o áudio sobrescrito por uma gravação
  posterior (num punch em camadas, apagar um clipe silencia toda a região
  temporal correspondente, incluindo as camadas somadas ali).
- A gravação fica em RAM até o STOP/REC (o WAV é escrito ao finalizar); não há
  gravação contínua em disco, então um travamento durante a gravação perde o
  trecho ainda não finalizado.
- Sem loop, automação, medidores por pista L/R separados, pan law configurável
  ou compensação de latência de monitoração. O punch-in/punch-out é global
  (mesmos pontos para todas as pistas armadas) e usa o modo em camadas aditivo
  em RAM existente do Seis (áudio antigo + entrada nova somados), sem versões
  `.punch` ou lanes separadas.
- Sem instalador/assinatura de código; o executável tem ícone próprio (carretel laranja, `assets/icon/seis.ico`, também definido como ícone da janela via `assets/icon/seisicon.png`).
- Limite de ~93 minutos por pista (16 384 chunks de 16 384 amostras) e de 2
  canais de entrada/saída pelo dispositivo.
- A licença do JUCE (AGPLv3 ou comercial) e os termos do ASIO SDK da Steinberg
  se aplicam à distribuição do executável.
