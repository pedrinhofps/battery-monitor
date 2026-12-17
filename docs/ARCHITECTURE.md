# Architecture / Arquitetura

## Approved / Aprovado

```text
native HID providers -> Battery Core ─┐
UPower / BlueZ -> Qt system adapters ─┴─> session D-Bus v1
  -> Desktop UI / KDE Plasma widget / Taurilanzi plugin
```

The approved stack is C++20, Qt 6 and Qt Quick/QML for the desktop. The core owns monitoring and is the single source of battery information. It can run independently from the GUI and avoid loading Qt Quick, QML or graphical libraries. Each native provider encapsulates device-specific protocol behavior. Clients consume central data through local IPC and leave hardware queries to the core and providers.

A stack aprovada é C++20, Qt 6 e Qt Quick/QML para o desktop. O núcleo controla o monitoramento e é a fonte única de dados de bateria. Ele pode operar independentemente da interface, sem carregar Qt Quick, QML ou bibliotecas gráficas. Cada provider nativo encapsula o protocolo de seu dispositivo. Os clientes consomem os dados centrais via IPC local e deixam as consultas de hardware para o núcleo e os providers.

## M06 / M07

The [session API](DBUS.md) serves read-only snapshots from the Qt-independent core. See provider policy and service verification.

A [API de sessão](DBUS.md) expõe estados somente para leitura do núcleo independente de Qt. Consulte política dos providers e verificação do serviço.


M08 merges system events into the service snapshot. M09 consumes that snapshot exclusively. Qt Quick runs only in the desktop.

M08 integra eventos do sistema ao estado publicado pelo serviço. M09 consome exclusivamente esse estado. Qt Quick fica restrito ao desktop.

M10 and M11 keep preferences and transition state in the Qt Core/D-Bus service. It owns the optional StatusNotifierItem and menu. Only the desktop decodes imported graphics. Closing releases the window process. Future clients can subscribe to the same [session contract](DBUS.md).

M10 e M11 mantêm preferências e estado das transições no serviço Qt Core/D-Bus. Ele controla o StatusNotifierItem opcional e seu menu. Só o desktop decodifica gráficos importados. Fechar libera o processo da janela. Clientes futuros podem assinar o mesmo [contrato de sessão](DBUS.md).


## Native scheduling / Agendamento nativo

One scheduler scans USB hidraw metadata at startup and every 10 s. Sorted VID/PID tables allow binary lookup per observed device. This periodic scan does not require libudev. Detection can lag one period and a disconnect entirely between scans may be missed. Legacy transports still re-enumerate their specific IDs when selected. HID queries require an independent check of the opened device. Unknown, blocked and absent profiles generate no writes.

Um agendador verifica metadados USB hidraw na partida e a cada 10 s. Tabelas ordenadas permitem busca binária por VID/PID observado. A varredura periódica dispensa libudev. A detecção pode demorar um ciclo e uma desconexão entre ciclos pode passar despercebida. Transportes legados ainda enumeram seus IDs específicos quando selecionados. Consultas HID exigem conferência independente do dispositivo aberto. Perfis desconhecidos, bloqueados e ausentes não geram escritas.

One pending job per logical ID. A FIFO feeds up to four reusable jthreads, released once no work remains at a scan. Missed ticks are skipped. Disappearance or replacement marks work obsolete under lock, then requests cancellation outside the lock. Shutdown joins the scheduler, signals workers and jobs, then joins workers. Drivers can still block until their bounded read returns. Four simultaneous slow exchanges can delay later jobs. Exceptions are isolated per job, process crashes are not. Results cannot overwrite a newer attachment after cancellation.

Uma tarefa pendente por ID lógico. Fila FIFO com até quatro jthreads reutilizáveis, liberadas quando a descoberta não tem mais trabalho. Ciclos perdidos são pulados. Remoção ou substituição invalida a tarefa sob trava e solicita cancelamento fora da trava. Ao encerrar, aguarda o agendador, sinaliza workers e tarefas e aguarda os workers. Drivers podem bloquear até o retorno da leitura limitada. Quatro operações lentas simultâneas podem atrasar a fila. Exceções ficam isoladas por tarefa, quedas do processo afetam todas. Resultados cancelados não substituem dados da nova conexão.

See [identity and source precedence](DBUS.md), measurements and [protocol gates](DEVICE_COMPATIBILITY.md). / Ver [identidade e prioridades](DBUS.md), medições e [critérios de protocolo](DEVICE_COMPATIBILITY.md).

## M16.3.4 · Components / Componentes

BlueZ and UPower remain the standard scalar sources. The existing Qt adapter also watches the optional session owner io.github.madeitdisfar.Podsd. It reads ObjectManager without activation only while the owner and a connected BlueZ identity exist. Relevant changes are coalesced for 75 ms. Generation checks reject late replies. No new worker, polling process, Bluetooth operation or runtime library. A single deadline timer also serves cached case expiry. The Qt-free component function validates levels and strips cached charge. See [API](DBUS.md) and [source limits](COMPATIBILITY_REVIEW.md).

BlueZ e UPower continuam como fontes padrão de nível único. O adaptador Qt existente também observa o serviço opcional de sessão io.github.madeitdisfar.Podsd. Lê ObjectManager sem ativação apenas com serviço ativo e identidade conectada no BlueZ. Agrupa mudanças relevantes por 75 ms e descarta respostas de gerações anteriores. Sem criar worker, processo de consulta, operação Bluetooth ou biblioteca em execução. O temporizador de prazos também atende à expiração do estojo. A função do núcleo sem Qt valida níveis e remove carga de dados antigos. Ver API e limites da fonte nos links acima.

## M16.3.4.1 · Grouped presentation / Apresentação agrupada

The provider still owns identity. Settings adds a preference row for the parent only after verifying the child key against ParentId and Component. An existing scalar preference is reused. Child settings are preserved. The shared client validates keys, handles expiry per reading, and orders by the parent position. Desktop and Plasma import the same Devices.js projection. Plasma filters first, so a selection can contain a whole set or individual batteries. A group has Parts and no Level. Display labels may distinguish equal names by stable ID order. They never determine membership. If Linux resumes reporting a real scalar when only an old case remains, the clients display the scalar. No additional timer, provider, dependency or wakeup.

O provider continua responsável pela identidade. As preferências acrescentam o conjunto só depois de validar a chave individual contra ParentId e Component. Reutiliza-se a preferência global existente e preservam-se as individuais. O cliente compartilhado valida as chaves, trata a expiração por leitura e ordena pela posição do conjunto. Desktop e Plasma importam a mesma projeção em Devices.js. O Plasma filtra antes de agrupar e permite selecionar o conjunto ou componentes. O grupo tem Parts e não tem Level. Rótulos iguais podem receber numeração pela ordem estável dos IDs. Rótulos nunca determinam a associação. Se o Linux voltar a informar um nível único quando restar apenas o estojo desatualizado, os clientes mostram o nível fornecido pelo Linux. Sem temporizador, provider, dependência ou ativação periódica adicional.

## M16.3.5.1 · System adapters / Adaptadores do sistema

SystemBatteries merges validated Qt Core/D-Bus readings before v1 publication. UPower topology changes rebuild the inventory. Property changes fetch only affected objects and retain independent mirror deadlines. Pending object reads coalesce changes. Generation checks discard previous inventories. The initial enumeration still fetches metadata before excluding internal batteries. BlueZ and podsd remain signal-driven.

KernelBatteries verifies the canonical HID parent and driver before reading a cached capacity. Optional libudev filters power_supply events. Without event support the service checks the class directory every 10 s. Uncovered candidates refresh every 10 s because cache updates need not generate events. A simulated directory watcher replaces the system path in tests only. OpenRazer checks an existing owner, enumerates on topology changes and introspects per device. One 10 s timer serves uncovered capable devices. Requests are asynchronous with 3 s deadlines. A failed inventory gets one delayed retry. An absent owner stops the timer. No extra thread, process, GTK, Qt Quick or HID protocol in these adapters. The native registry, scheduler and four-worker bound are unchanged.

SystemBatteries reúne leituras validadas em Qt Core/D-Bus antes da publicação v1. Mudanças de topologia no UPower recompõem o inventário. Mudanças de propriedades consultam só os objetos afetados e preservam os prazos independentes dos espelhos. Consultas pendentes agrupam mudanças. Verificações de geração descartam inventários anteriores. A enumeração inicial ainda obtém metadados antes de excluir baterias internas. BlueZ e podsd continuam por sinais.

KernelBatteries verifica o ancestral HID canônico e o driver antes de ler capacidade em cache. A libudev opcional filtra eventos power_supply. Sem suporte a eventos, o serviço confere o diretório da classe a cada 10 s. Candidatos sem outra fonte atualizam a cada 10 s porque o cache pode mudar sem eventos. Somente nos testes um observador de diretório simulado substitui o caminho do sistema. OpenRazer verifica o proprietário ativo, enumera na mudança de topologia e faz introspecção por dispositivo. Um temporizador de 10 s atende os aparelhos compatíveis sem outra fonte. Consultas assíncronas com prazo de 3 s. Falha de inventário permite uma repetição posterior. Sem proprietário o temporizador para. Sem thread, processo, GTK, Qt Quick ou protocolo HID extra nesses adaptadores. Registro nativo, agendador e limite de quatro workers preservados.

## M16.3.5.2 · [Headsets](COMPATIBILITY_REVIEW.md)

The sorted receiver catalog reuses the discovery scan, USB identity and opened-handle checks. Match the generic HID driver, interface 03, top-level collection, numbered input/output and byte data before any native request. Recheck the instance and driver before each write and after the exchange. Ignore unrelated input IDs within the read budget without logging them. No periodic process or per-model thread. Driver-owned Arctis and Void supplies use the existing Qt Core adapter and event filter. Only the allowlisted kernel fallback reads cached capacity. No generic sysfs battery sweep.

O catálogo ordenado reutiliza a descoberta, a identidade USB e a verificação do handle aberto. Exigir driver HID genérico, interface 03, coleção principal, entrada e saída numeradas e dados em bytes antes de qualquer consulta nativa. Reconferir instância e driver antes de cada escrita e depois da troca. Ignorar outros IDs de entrada dentro do prazo sem registrá-los. Sem processo periódico ou thread por modelo. Fontes Arctis e Void controladas pelo driver usam adaptador Qt Core e filtro de eventos existentes. Só a alternativa autorizada do kernel lê a capacidade em cache. Sem varredura genérica de baterias sysfs.

## M16.3.5.3–4 · Integration / Integração

Classified inputs reuse the native scheduler, kernel cache and OpenRazer paths. [Identity and arbitration](DBUS.md) are independent of display names. UPower updates coalesce per enumerated object. If a property changes before a batch completes, keep the last published entry for that path until its follow-up read. Timestamp-only changes refresh known native mirrors without rescanning unrelated devices. Direct and mirrored cache readings share presence, online and status checks for identified driver supplies. The mirror check does not read capacity again.

Entradas classificadas reutilizam agendador nativo, cache do kernel e OpenRazer. Identidade e prioridade independem do nome exibido. O UPower agrupa mudanças por objeto enumerado. Se uma propriedade mudar antes do fim do lote, preservar a última entrada publicada desse caminho até a releitura. Mudança só de horário atualiza espelhos nativos conhecidos sem varrer outros aparelhos. Para fontes identificadas do driver, cache direto e espelhado compartilham verificações de presença, conexão e estado. Conferir o espelho dispensa reler a capacidade.

## M17.1 · Taurilanzi

Independent native Qt 6 client → local host WebSocket + read-only session v1. One renderer shared by keys and previews. The host owns settings by context. No link to Battery Monitor binaries or acquisition code.

Cliente nativo Qt 6 independente → WebSocket local do host + sessão v1 somente leitura. Renderizador único para teclas e prévias. Host mantém configurações por contexto. Sem vínculo binário com o Battery Monitor ou código de aquisição.

## M17.3 · M17.4

The same two UUIDs and optional JSON fields preserve old placements. The renderer lays out each column independently. The bar, caption and percentage reserve their space before icon fitting. The inspector coalesces input for 32 ms and receives actual key PNGs. Because the fork serializes placement settings in the inspector URL, the browser converts selected files to small raster images and sends them separately. The executable validates and re-encodes PNGs, stores them under its own XDG data directory and accepts only SHA-256 references for lookup. No arbitrary path input, new runtime library, collection service or core changes.

Os dois UUIDs mantidos e campos JSON opcionais preservam as posições antigas. Cada coluna é composta de forma independente. Barra, legenda e porcentagem reservam espaço antes do ajuste do ícone. O inspetor agrupa alterações por 32 ms e recebe os PNGs reais da tecla. Como o fork serializa ajustes na URL do inspetor, o navegador rasteriza arquivos selecionados em dimensões pequenas e envia as imagens separadamente. O executável valida e recodifica PNGs, grava em sua própria pasta XDG e aceita apenas referências SHA-256 na leitura. Sem caminhos arbitrários, biblioteca adicional de execução, serviço de aquisição ou alterações no núcleo.

## Solid Collection

The desktop, Plasma bridge and plugin compile the same eight SVGs as Qt resources. QSvgRenderer draws a transparent square mask at the requested pixel size. QPainter SourceIn applies tint through its alpha. Qt Quick receives a PNG in memory. Only the fixed collection uses this path. Import validation remains separate.

O desktop, a ponte Plasma e o plugin incorporam os mesmos oito SVGs como recursos Qt. QSvgRenderer desenha uma máscara quadrada transparente no tamanho solicitado. QPainter SourceIn aplica a cor pelo alfa. Qt Quick recebe um PNG em memória. Só a coleção fixa usa esse caminho. A validação de importações continua separada.

Service1 v1 restricts icon names. The desktop writes optional visual overrides by opaque device ID in `$XDG_CONFIG_HOME/battery-monitor/icon-styles.json` (default root `~/.config`). Plasma watches the directory and only reads. An absent entry uses the existing Outline or imported choice. The plugin persists `iconCollection` and `iconSolid` per item in host settings alongside the original `icon` and `iconAsset`. No acquisition or D-Bus changes.

Service1 v1 restringe os nomes de ícones. O desktop salva ajustes visuais opcionais por ID opaco no arquivo acima. O Plasma observa o diretório e apenas lê. Sem entrada, vale a opção Outline ou importada já configurada. O plugin guarda `iconCollection` e `iconSolid` por item no host ao lado de `icon` e `iconAsset` originais. Aquisição e D-Bus permanecem intactos.
