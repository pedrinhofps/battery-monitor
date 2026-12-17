# M14 · Performance and methodology / Desempenho e metodologia

## M16.3.6.1 · Linux memory / Memória no Linux

**PSS is primary, RSS complementary.** For the unchanged targets compare the service alone with 15 MB and simultaneous service + desktop with 80 MB. Keep idle CPU ≤0.1% of one core. Report both memory measures, sampling conditions and duration. Use decimal MB for those targets (1 KiB = 1024 bytes). Keep the earlier 5/8/50 MiB PSS references, 0.5% monitoring reference and 10 MiB widget reference separate. Historical results below keep their original interpretation. No retroactive pass. PSS sharing varies with other processes. Neither metric replaces physical validation or measurements during real use.

**PSS principal, RSS complementar.** Para as metas inalteradas comparar serviço isolado com 15 MB e soma simultânea de serviço e janela com 80 MB. Manter CPU em repouso ≤0,1% de um núcleo. Informar ambas as medidas, condições e duração. Usar MB decimais nessas metas (1 KiB = 1024 bytes). Separar as referências anteriores de 5/8/50 MiB PSS, 0,5% em monitoramento e 10 MiB do widget. Resultados históricos abaixo preservam sua interpretação original. Sem aprovação retroativa. A divisão proporcional depende dos outros processos. Nenhuma métrica substitui validação física e medições em uso real.

| Packaged RC / RC empacotada | PSS | RSS | CPU |
|---|---:|---:|---:|
| Desktop + service / Janela + serviço | 27332 | 87148 | <0.0334% |
| After close / Após fechar | 2733 | 16548 | <0.0334% |
| Empty panel / Painel vazio | 251863 | 428028 | — |
| One inline widget / Um widget direto | 253912 | 430540 | — |
| Increment / Acréscimo | +2049 | +2512 | — |

One isolated run per scenario on the CachyOS host. Real package binaries with no devices or external owners, offscreen software rendering, 3 s settling then 31 samples at 1 s intervals per phase. No measured CPU ticks at 100 Hz. PSS below both proposals, RSS above both. Separate virtual Wayland shell, same 32 px empty top panel then the packaged widget with two manually selected synthetic devices. 3 s settling and 11 samples over 10 s each. Difference of whole-shell medians includes startup, caches and background drift. Do not add the whole shell to the application or generalize this single short delta to popups, multiple instances, long sessions or different graphics.

Uma rodada isolada por cenário no CachyOS. Binários empacotados sem dispositivos ou serviços externos, renderização por software fora da tela, 3 s de estabilização e 31 amostras por fase a cada 1 s. Nenhum tick de CPU medido a 100 Hz. PSS abaixo de ambas as propostas, RSS acima de ambas. Em sessão Wayland virtual separada, mesmo painel superior de 32 px vazio e depois com widget empacotado e dois dispositivos sintéticos selecionados manualmente. Estabilização de 3 s e 11 amostras em 10 s por fase. Diferença entre medianas do shell inteiro inclui inicialização, caches e variação de fundo. Não somar todo o Plasma ao aplicativo nem extrapolar essa diferença curta para popup, várias instâncias, sessões longas ou outros gráficos.

## Reproduction / Reprodução

CachyOS 7.3.8-1-cachyos-eac · AMD Ryzen 5 7600X · Plasma 6.8.4 · Qt 6.12.1 · GCC 16.2.1 · HIDAPI 0.15 · Release. OpenGL ES 3.2 NVIDIA RTX 5070 / 620.85.02 (QSG_INFO).

```sh
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release -j4
cmake --build build/release --target bench-core
for mode in simulation session render widgets cycles lifetime control toggle; do
    ./tools/bench.sh build/release "build/evidence/m14/$mode" "$mode" || break
done
python3 tools/bench_summary.py build/evidence/m14
```

Use separate output stems. The scripts use Linux procfs, Python 3 with dbus and GLib bindings, Git, pacman, Bash, procps, util-linux, D-Bus, virtual Wayland KWin and Plasma with KPackage. Temporary HOME/XDG and session bus. Simulations redirect the system bus too. Only with authorized receiver access and all other monitors stopped, run `./tools/bench.sh build/release build/evidence/m14/native hardware`. It uses the real system bus and normal battery requests. The process check cannot detect every third-party client.

Use nomes de saída distintos. Os scripts usam procfs Linux, Python 3 com módulos dbus e GLib, Git, pacman, Bash, procps, util-linux, D-Bus, KWin Wayland virtual e Plasma com KPackage. HOME/XDG e barramento de sessão temporários. As simulações redirecionam também o barramento de sistema. Execute o comando hardware acima somente com acesso autorizado aos receptores e demais monitores parados. Usa o barramento de sistema real e as consultas normais de bateria. A verificação de processos pode deixar de detectar clientes de terceiros.

CSV samples use monotonic time and /proc/PID/smaps_rollup in KiB. Private = Private_Clean + Private_Dirty. CPU = 100 × Δ(utime + stime) / (100 ticks/s × elapsed seconds). Zero means below tick resolution. Threads from stat, open descriptors from fd. JSON records startup, settling (usually 3 s), transitions and environment. Device signal times reflect GLib delivery at sampling, with unchanged states omitted by the service. Totals sum simultaneous processes before computing medians. RSS double counts shared pages. PSS varies with other processes. No subtraction of system noise.

Os CSVs usam relógio monotônico e smaps_rollup em KiB. Memória privada soma páginas privadas limpas e modificadas. CPU em porcentagem de um núcleo pelo tempo de usuário e sistema dividido pelo tempo decorrido, com resolução de 10 ms. Zero indica valor abaixo da resolução. Threads via stat e descritores via fd. JSON registra início, estabilização (geralmente 3 s), transições e ambiente. Sinais refletem entrega pela GLib durante a amostragem. O serviço omite estados iguais. Totais somam processos simultâneos antes da mediana. RSS soma páginas compartilhadas mais de uma vez. PSS depende de outros processos. Sem desconto de ruído do sistema.

## Measurements / Medições

Medians in MiB / Medianas em MiB. CPU % of one core / de um núcleo. G–I cover the whole shell / abrangem o shell inteiro.

| Scenario / Cenário | s | n | RSS | PSS | Private / Privada | CPU % |
|---|---:|---:|---:|---:|---:|---:|
| A · simulated core / núcleo simulado |300|61|3.98|0.35|0.29|0|
| B · real service / serviço real |300|61|17.28|3.47|2.80|0.213|
| C · real + tray / real + bandeja |60|31|17.46|3.41|2.87|0.233|
| D · window + fixture / janela + simulação |300|61|103.62|29.08|19.77|0.010|
| E · after close / após fechar |30|16|15.93|2.07|1.41|0|
| F · service after 20 closes / serviço em 20 fechamentos |8.62|20|15.94|2.09|1.42|0|
| G · inline / direto |24|13|416.33|256.57|224.49|0.042|
| H · popup |24|13|427.91|265.83|235.24|0.167|
| I · three / três |24|13|429.96|269.49|237.30|0.042|
| J · offline |12|7|83.25|25.51|18.98|0|
| J · recovered / recuperado |14|8|100.79|27.25|19.21|0|
| K · absent / ausente |30|16|15.03|1.95|1.34|0|
| L · timeout |30|16|15.74|2.15|1.59|0|

A checked 32 observations per simulated provider (two at 10 s intervals), ready in 1.09 ms. B/C used M14 in one continuous run with a simulated tray watcher in C. Service name acquired in 6.09 ms, 22 Devices updates in 367 s (~0.06/s), four threads, 8–12 descriptors, private change +112/+4 KiB. MCHOSE remained current. ATK went from current to stale at about 35 s and unavailable by 85 s without observed recovery. Signals cannot count HID writes. No second hardware series or timing changes.

A verificou 32 observações por provider simulado (dois a cada 10 s), pronto em 1,09 ms. B/C usaram M14 em sequência, com observador de bandeja simulado em C. Nome adquirido em 6,09 ms, 22 atualizações de Devices em 367 s (~0,06/s), quatro threads, 8–12 descritores, variação privada +112/+4 KiB. MCHOSE manteve leitura atual. ATK passou a desatualizado por volta de 35 s e indisponível aos 85 s, sem recuperação observada. Sinais não permitem contar escritas HID. Sem segunda série física ou ajustes de temporização.

D–F and J used one synthetic device and software rendering. First desktop name acquired in 426 ms, warm median 36.7 ms (20 starts), including polling and session startup overhead, before any guarantee of first paint. Six device signals per service lifetime including startup and scripted faults. F sampled after each GUI exit, +8 KiB private over 20 cycles, stable 3 threads and 8 descriptors. K/L forced absence and repeated timeouts. Use session-final and simulation-final. First runs saved data but editing the wrapper during execution caused a shell syntax error at teardown. Both reruns exited cleanly.

D–F e J usaram um dispositivo simulado e renderização por software. Nome do desktop adquirido em 426 ms na primeira vez, mediana de 36,7 ms nas 20 seguintes, incluindo verificação e custos da sessão, sem medir o primeiro quadro. Seis sinais de dispositivos por execução do serviço, incluindo início e falhas programadas. F mediu após cada saída da GUI, +8 KiB privados em 20 ciclos, 3 threads e 8 descritores estáveis. K/L forçaram ausência e timeouts consecutivos. Usar session-final e simulation-final. As primeiras séries salvaram os dados, mas uma edição do script durante a execução causou erro de sintaxe ao encerrar. Ambas as repetições terminaram normalmente.

## Rendering / Renderização

Four simulated devices, light theme, English, 868×652, virtual Wayland, software then OpenGL. Each backend settled 3 s, rested 20 s and received 150 nonvisual settings edits over 15 s. Compare before (M14) and after (dfe9268). The regression test verifies unchanged cards no longer trigger model replacement. Both backends used 0.04 CPU s during edits in each build. Changes in shared memory cannot be attributed solely to the patch. Startup order favors the second backend. No frame pacing measurement. Keep the existing backend policy.

Quatro dispositivos simulados, tema claro, inglês, 868×652, Wayland virtual, software seguido de OpenGL. Cada backend estabilizou 3 s, ficou 20 s em repouso e recebeu 150 edições sem efeito visual em 15 s. O teste confirma que cartões iguais dispensam substituição do modelo. Ambos usaram 0,04 s de CPU nas edições em cada build. A variação de memória compartilhada não pode ser atribuída só à correção. A ordem de início favorece o segundo backend. Sem medição de fluidez. Mantida a política de renderização.

| Window only / Só janela | Idle PSS MiB before → after / Repouso antes → depois | Private Δ KiB during edits / Privada nas edições |
|---|---:|---:|
| Software |31.43 → 26.99|+212 → +88|
| OpenGL |131.43 → 127.05|+332 → −172|

## Plasma 6

Virtual 36 px top panel with simulated data. Only the staging copy received a click timer and destruction markers. G added 1.71 MiB PSS over an empty panel (254.86). H added 9.16 over the warmed empty panel (256.67). I added 14.63 for three instances over the first baseline. After removal the shell still used 263.94. A separate cold start (cycles) added 12.53 for the first popup. Differences include Plasma, loaded libraries, allocator and graphics caches.

Painel superior virtual de 36 px com dados simulados. Só a cópia temporária recebeu temporizador de clique e marcadores de destruição. G acrescentou 1,71 MiB de PSS ao painel vazio (254,86). H acrescentou 9,16 ao painel vazio já aquecido (256,67). I acrescentou 14,63 para três instâncias sobre a primeira referência. Após a remoção o shell ainda usava 263,94. Em outra sessão fria (cycles) o primeiro popup acrescentou 12,53. As diferenças incluem Plasma, bibliotecas carregadas, alocador e caches gráficos.

In separate sequential shells (lifetime-quiet and control-quiet), ten add/open/remove cycles each logged ten openings and ten destructions. Private median rose from 225.51 to 251.03 MiB with Battery Monitor and from 226.61 to 238.50 with a blank QML control, measured over 30 s after settling. The earlier lifetime/control runs overlapped other test shells. The control explains part of the retention. It cannot isolate the remaining cost. The offscreen sanitizer test destroyed 100 rendered delegates without a reported leak.

Em shells sequenciais separados (lifetime-quiet e control-quiet), dez ciclos de adicionar, abrir e remover registraram dez aberturas e dez destruições em cada série. A mediana privada passou de 225,51 para 251,03 MiB com Battery Monitor e de 226,61 para 238,50 com controle QML vazio, observados por 30 s após estabilizar. As séries anteriores lifetime/control coincidiram com outros shells de teste. O controle explica parte da retenção. O custo restante não foi isolado. O teste fora de tela com sanitizers destruiu 100 componentes renderizados sem vazamento apontado.

A single instance (toggle) logged 30 openings in 60 clicks. Whole-shell private memory increased by 20,052 KiB including initial load. It remained unchanged over the final 24 s at rest, with 11 threads and 103 descriptors. CPU was 0.742% during clicks and 0.042% afterwards. Growth under repeated interaction warrants longer profiling before claiming bounded memory. No confirmed application leak or evidence supporting a cache purge in the host.

Uma instância (toggle) registrou 30 aberturas em 60 cliques. A memória privada do shell aumentou 20.052 KiB incluindo a carga inicial. Permaneceu constante nos 24 s finais em repouso, com 11 threads e 103 descritores. CPU de 0,742% durante os cliques e 0,042% depois. O crescimento sob interação repetida exige análise mais longa antes de afirmar que a memória é limitada. Sem vazamento confirmado no aplicativo ou evidência que justifique limpar caches do hospedeiro.

## Assessment / Avaliação

B/C/D fit the 5/8/50 MiB PSS references, including observed peaks. The proposed 15/80 MB limits had no specified metric at M14. B and D exceed them by RSS. B and C were below 0.5% during monitoring but above 0.1% with no user interaction. D was below 0.1%. The widget does not consistently fit 10 MiB. No single measurement establishes a long-term upper bound. No sanitizer figures are used for performance.

B/C/D ficaram dentro das referências de 5/8/50 MiB de PSS, inclusive nos picos observados. As propostas de 15/80 MB não especificavam métrica no M14. B e D as ultrapassam por RSS. B e C ficaram abaixo de 0,5% em monitoramento, acima de 0,1% sem interação. D ficou abaixo de 0,1%. O widget nem sempre fica em 10 MiB. Nenhuma medição estabelece limite de longo prazo. Desempenho avaliado sem sanitizers.

## M16.3.6.2 · Installed service / Serviço instalado

CachyOS, real Wayland session, both receivers, normal 10 s polling. No builds or regression suites during these phases. 1 Hz including both endpoints, 100 ticks/s, CPU on one logical core, medians in KiB from smaps_rollup. For the open window, sum simultaneous samples before taking the median. Read-only D-Bus sampling adds work. The service thread count includes the main and D-Bus threads, plus the scheduler since the RC. Worker counts inferred from thread totals and the implementation with two active native providers. Ceiling remains four.

CachyOS, sessão Wayland real, ambos os receptores, ciclo normal de 10 s. Sem compilações nem suítes de regressão nessas fases. 1 Hz incluindo os extremos, 100 ticks/s, CPU em um núcleo lógico, medianas em KiB de smaps_rollup. Com janela aberta, soma das amostras simultâneas antes da mediana. A leitura D-Bus adiciona trabalho. Threads do serviço incluem principal e D-Bus, mais o agendador desde a RC. Workers inferidos do total de threads e da implementação com dois providers nativos ativos. Teto mantido em quatro.

| Version / Versão | Phase / Fase | s | PSS | RSS | Peak PSS / Pico | CPU % | Threads | Workers |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 1.0.2 | Background / Fundo | 90 | 3514 | 18324 | 3514 | 0.267 | 4 | 2 |
| RC | Background / Fundo | 90 | 3728 | 18560 | 3785 | 0.278 | 5 | 2 |
| RC | Open, combined / Aberta, soma | 60 | 31102 | 107452 | 31198 | 0.317 | 5 + 5 | 2 |
| RC | Closed / Fechada | 60 | 3851 | 18652 | 3855 | 0.283 | 5 | 2 |
| 1.1.0 | Background / Fundo | 90 | 3756 | 18644 | 3825 | 0.289 | 5 | 2 |
| 1.1.0 | Open, combined / Aberta, soma | 60 | 36094 | 108356 | 36462 | 0.350 | 5 + 5 | 2 |
| 1.1.0 | Closed / Fechada | 60 | 4007 | 18712 | 4011 | 0.300 | 5 | 2 |

**1.1.0** · Dec 16 background, Dec 17 open and closed after a new login. Excluded the interrupted 25-sample series. The first window included the previous byte-identical Plasma bridge still mapped in the shell. The next login loaded the installed inode. PSS met both targets, RSS exceeded both. Sampled background CPU was 0.022 percentage points above 1.0.2 and exceeded 0.1%. Different sessions and receiver states limit comparisons. No separate production widget cost inferred. A further 60 s with the desktop closed and only two /proc CPU readings, without the D-Bus sampler, yielded 18 ticks at 100 Hz (0.300%).

**1.1.0** · Fundo em 16/12, janela aberta e fechada em 17/12 após novo login. Excluída a série interrompida de 25 amostras. Na primeira janela o Plasma ainda mapeava a biblioteca anterior de conteúdo idêntico. No login seguinte carregou o inode instalado. PSS dentro das duas metas, RSS acima de ambas. CPU em segundo plano durante a coleta ficou 0,022 ponto percentual acima da 1.0.2 e ultrapassou 0,1%. Sessões e estados dos receptores diferentes limitam a comparação. Sem inferir custo isolado do widget em produção. Em mais 60 s com a janela fechada e apenas duas leituras de CPU em /proc, sem o coletor D-Bus, foram 18 ticks a 100 Hz (0,300%).

1.0.2 had an old ATK sample. The RC started without one. Both saw timeouts and current MCHOSE readings in the 90 s windows. RC background +214 KiB PSS, +236 KiB RSS and +0.011 percentage points of CPU. Different uptimes and cache state. No attribution of that small CPU difference. Both exceed the idle target under observation. RC PSS within 15/80 MB, RSS above both. Whole production Plasma PSS/RSS 443527/607028 before and 258048/413384 after shell restart in the background windows. These include the entire shell. Do not attribute the drop to the widget.

A 1.0.2 tinha leitura anterior do ATK. A RC iniciou sem ela. Ambas tiveram timeouts e leituras atuais do MCHOSE nas janelas de 90 s. RC em segundo plano +214 KiB PSS, +236 KiB RSS e +0,011 ponto percentual de CPU. Tempos de execução e caches diferentes. Sem atribuição causal da pequena diferença de CPU. Ambas ultrapassaram a meta de repouso em observação. PSS da RC dentro de 15/80 MB, RSS acima de ambas. PSS/RSS do Plasma inteiro nas janelas de fundo antes e depois de reiniciar o shell nos valores acima. Não atribuir a queda ao widget.

**Widget** · Installed RC copied into an isolated Plasma Wayland session. A 32 px empty panel, then one inline widget with two synthetic selections. After 3 s settling, 31 samples per phase over 30 s. Shell PSS/RSS 248922/427120 → 250907/429452 KiB, **+1985/+2332 KiB**. Whole-shell CPU 0.166 → 0.066%, threads 10–17 → 10. Loaded bridge verified. Single run with caches, shell drift and PipeWire/teardown warnings. No direct personal widget cost or CPU reduction inferred.

**Widget** · RC instalada copiada para sessão Plasma Wayland isolada. Painel vazio de 32 px, depois um widget direto com duas seleções sintéticas. Após 3 s de estabilização, 31 amostras por fase em 30 s. PSS/RSS do shell **+1985/+2332 KiB**. CPU do shell inteiro 0,166 → 0,066%, threads 10–17 → 10. Biblioteca carregada conferida. Execução única com caches, variação do shell e avisos de PipeWire e encerramento. Sem inferir custo direto do widget pessoal ou redução de CPU.

<a id="m175"></a>
## M17.5 · Taurilanzi 1.0.0

[Samples / Amostras](plugin.csv) · `bash plugins/taurilanzi/tests/endurance.sh` · 300 s × 7 · 31 samples / amostras each / por cenário · KiB · Δ final − initial / inicial.

One plugin process per simulated host, no children at samples. Seven independent private buses ran in parallel. CPU is cumulative schedstat across threads as a percentage of one core. PSS and RSS from smaps_rollup exclude the browser, host and fixture. Solid keys. Open, closed, battery and appearance use Wide × 3. Battery changed every 10 s. With PI open the simulated host sent 25 accent edits/s. Frames count setImage after warm-up. The first run stopped at 270 s and was excluded.

Um processo do plugin por host simulado, sem filhos nas amostras. Sete barramentos privados independentes em paralelo. CPU acumulada por schedstat das threads em percentual de um núcleo. PSS e RSS de smaps_rollup excluem navegador, host e simulador. Teclas Solid. Inspetor aberto, fechado, bateria e aparência usam Wide × 3. Bateria mudou a cada 10 s. Com inspetor aberto o host simulado enviou 25 edições de destaque/s. Quadros contam setImage após aquecimento. Primeira execução interrompida aos 270 s e excluída.

| Scenario / Cenário | CPU % | PSS median / mediana | Peak / Pico | Δ | RSS median / mediana | Peak / Pico | Δ | Frames / Quadros |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| One / Uma | 0.00024 | 10938 | 11189 | +251 | 47856 | 47856 | +0 | 0 |
| Three / Três | 0.00023 | 11257 | 11398 | +141 | 48380 | 48380 | +0 | 0 |
| Wide × 3 | 0.00025 | 10968 | 11014 | +47 | 47916 | 47916 | +0 | 0 |
| PI open / aberto | 0.00022 | 11126 | 11688 | +563 | 48196 | 48196 | +0 | 0 |
| PI closed / fechado | 0.00027 | 11112 | 11697 | +585 | 47940 | 47940 | +0 | 0 |
| Battery / Bateria | 0.02779 | 11702 | 11967 | +1014 | 48632 | 48636 | +752 | 30 |
| Appearance / Aparência | 6.83709 | 11450 | 12202 | +1087 | 48124 | 48364 | +524 | 7500 |

Idle RSS stayed constant. Active RSS rose by 752 KiB for battery and 524 KiB for appearance. PSS rose by up to 1087 KiB including a final jump as concurrent jobs ended. Sharing affects PSS. Five minutes cannot rule out a slow leak.

RSS constante em repouso. Sob carga aumentou 752 KiB para bateria e 524 KiB para aparência. PSS subiu até 1087 KiB incluindo salto no fim, quando tarefas simultâneas terminaram. O compartilhamento afeta PSS. Cinco minutos não excluem vazamento lento.

**Paired comparison / Comparação pareada** · `sh plugins/taurilanzi/tests/benchmark.sh` · M17.4 method / Método M17.4. Four seconds per scenario, Outline, concurrent endurance work. Solid 0.2.1-dev-solid → 1.0.0, 100 edits at 25/s, CPU 6.3418 → 7.1929% and 6.6002 → 6.4470% on repeat. Second pair active PSS/RSS 10935/47000 → 10933/47024 KiB. Idle CPU 0.0000% in both pairs. M17.4 recorded 5.8836% active in an earlier session. The two tested executables are byte-identical. No consistent direction in the paired difference.

Quatro segundos por cenário, Outline, com medição prolongada em paralelo. Valores acima para duas rodadas de 100 edições a 25/s. CPU em repouso 0,0000% nas duas. M17.4 registrou 5,8836% em atividade em outra sessão. Os dois executáveis comparados são idênticos. A diferença mudou de sentido entre rodadas.

The 0.1% service idle target remains unmet in the historical 1.1.0 production sample (0.300%). Its PSS met the 15/80 MB targets, RSS exceeded both. No new production measurement. These targets describe the service and desktop, not the optional plugin.

A meta de 0,1% do serviço continua não atingida na amostra histórica de produção 1.1.0 (0,300%). PSS cumpriu as metas de 15/80 MB e RSS superou ambas. Sem nova medição de produção. Essas metas abrangem serviço e desktop e não se aplicam ao plugin opcional.
