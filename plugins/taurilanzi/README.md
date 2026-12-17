# Battery Monitor · Taurilanzi · 1.0.0

## English

Linux x86-64 build. Requires [pedrinhofps/taurilanzi](https://github.com/pedrinhofps/taurilanzi/tree/158e7f7866d1f699aa521ad81a08c880d5c5dff7) with native Stream Deck support, Qt 6 Base with DBus and offscreen platform, Qt 6 SVG, Qt 6 WebSockets and Battery Monitor 1.2.0 or 1.1.1 running Service1 in the same session. Built on CachyOS with Qt 6.12.1. No font downloads. The inspector is in Brazilian Portuguese.

1. In the download directory, run `sha256sum -c BatteryMonitor-1.0.0.zip.sha256`. Proceed only on success.
2. In the Taurilanzi plugin store choose **Install by hand → Install from a file…** and select the whole ZIP. Import may replace an existing version with the same UUID.
3. Place **Device Battery** on a square key or **Battery Dashboard** on the Wide Key. Leave the host image unset as it takes precedence. Pick a device in the inspector. On Wide add up to three selections total, reorder with arrows and choose a numbered tab above the sections to style that item. The preview uses the key PNG. The host automatically saves each placement.
4. To remove, clear the desired actions from keys, then open Battery Monitor in the plugin list, choose **Remove** and confirm. The desktop and service remain installed.

Under **Ícones → Coleção**, choose Outline (default) or Solid. Pick a shape or use automatic selection. Each Wide item has its own collection, size, tint, opacity and position. Imported images remain under Outline → Imagem própria and return when switching back. Solid falls back to the generic battery for unmatched devices.

Press defaults to no action. Opening runs /usr/bin/battery-monitor. Accent, bar, automatic/custom/hidden text and font families are per selection. Search installed families in the font fields. Missing fonts use the default. Solid or transparent background applies to the key. Alpha reveals the host background and final output is opaque. The host does not enforce key shape per action.

Retained levels have no prefix. Missing readings or service show --%. Sets occupy one selection with separate rows (E left, D right, C case) or select a component. Sets support optional explicit icons and individual bars. No average, carousel or experimental label. Long captions may be elided. The new version awaits owner testing in the host and on the LCD, including D200X. The plugin leaves the installed Battery Monitor unchanged.

### Upgrade and use

- Import over the previous version without deleting actions. UUID and both action IDs stay unchanged. Existing settings load directly. To roll back, reimport your saved previous ZIP. Back up profiles separately.
- **Layout** offers classic, minimal and focus presets. Offsets are pixels. Normal mode fits available space, reserving the bar and text first. Icon size never rescales other elements. Free placement allows deliberate overlap. Check the preview. Wide shares background, separators and press behavior. Copying style preserves IDs, order and captions. Appearance resets keep selections.
- **Appearance** supports fixed color, inclusive thresholds or linear interpolation from 0 to 100. Only colors interpolate. Element colors override inheritance. Click the swatch for palette, hex, saturation, brightness, hue and alpha. Reset color restores inheritance. Up to eight recent colors use inspector origin storage when available. A different host port can have a different history.
- **Background** supports directional gradients and cover, contain or stretched images. Percentage positioning affects overflow or margins. **Icons** offers bundled shapes, hiding or proportional custom images with optional tint. Use slider or number. **Percentage** and **Text** have independent family, maximum size, weight, alignment, color and position. Qt fits available space. Groups prioritize rows in automatic mode. Pick an explicit icon to show it and optionally enable individual component bars.
- **Behavior** allows optional charging only from explicit current data. Ghost and V9 Pro 2 never show charging. The plugin initiates no hardware queries.
- **Local images** accept PNG up to 4 MiB, 4096 per side and 12 million pixels, or basic geometric SVG up to 256 KiB and 600 elements without styles, scripts, references or external content. Export complex SVG as PNG. The inspector rasterizes at up to 196 px for icons or 452 px for backgrounds. Validated PNGs are stored by SHA-256 under `$XDG_DATA_HOME/io.github.pedrinhofps.batterymonitor/images/` (default base `~/.local/share/`). Only the ID enters the profile. Keep that directory to reuse images. Resetting styles or removing the plugin leaves the files intact.

## Português brasileiro

Linux x86-64. Requer o fork [pedrinhofps/taurilanzi](https://github.com/pedrinhofps/taurilanzi/tree/158e7f7866d1f699aa521ad81a08c880d5c5dff7) com suporte a plugins nativos Stream Deck, Qt 6 Base com DBus e plataforma offscreen, Qt 6 SVG, Qt 6 WebSockets e Battery Monitor 1.2.0 ou 1.1.1 com Service1 na mesma sessão. Compilado no CachyOS com Qt 6.12.1. Sem downloads de fontes. O inspetor está em português.

1. Na pasta de download, execute `sha256sum -c BatteryMonitor-1.0.0.zip.sha256`. Prossiga apenas se conferir.
2. Na loja de plugins do Taurilanzi, escolha **Instalar manualmente → Instalar de um arquivo…**. Selecione o ZIP inteiro. A importação pode substituir uma versão com o mesmo UUID.
3. Use **Device Battery** em uma tecla quadrada ou **Battery Dashboard** na Wide Key. Deixe a tecla sem imagem personalizada do host, que teria prioridade. Escolha o dispositivo pelo inspetor. Na Wide, adicione até três seleções no total e use as setas para reordenar. Escolha a aba numerada acima das seções para ajustar o item. A prévia usa o mesmo PNG da tecla. O host salva cada posição automaticamente.
4. Para remover, retire as ações das teclas desejadas e, na lista de plugins, abra Battery Monitor → **Remover** e confirme. Isso não desinstala o aplicativo nem o serviço.

Em **Ícones → Coleção**, escolha Outline (padrão) ou Solid. Selecione o desenho ou use Automático. Cada item da Wide tem coleção, tamanho, cor, opacidade e posição próprios. A imagem importada fica em Outline → Imagem própria e volta ao trocar de coleção. Solid usa a bateria genérica quando não há desenho correspondente.

O padrão ao pressionar é nenhuma ação. A opção de abrir executa /usr/bin/battery-monitor. Acento, barra, texto automático, personalizado ou oculto e famílias de fonte são individuais. Pesquise a família instalada nos campos de fonte. Uma família ausente usa a padrão. O fundo sólido ou transparente é comum à tecla. Alfa revela o fundo do host e a saída final é opaca. O host não restringe a forma da tecla por ação.

Nível retido aparece sem prefixo. Sem leitura ou sem serviço aparece --%. Conjuntos ocupam uma seleção com níveis separados (E esquerdo, D direito, C estojo) ou permitem escolher um componente. No conjunto, ícone e barras por componente são opcionais. Sem média, carrossel ou rótulo experimental. Legendas longas podem ser abreviadas. A versão nova aguarda teste no host pessoal e no LCD, inclusive D200X. Não importa nem altera o Battery Monitor instalado.

### Atualização e uso

- Importe por cima da versão anterior, sem apagar as ações. O UUID e os dois IDs de ação continuam iguais. As configurações antigas são lidas diretamente. Para voltar, reimporte o ZIP anterior guardado. Faça backup dos perfis separadamente.
- **Layout** oferece Clássico, Mínimo e Destaque. Os ajustes são deslocamentos em pixels. O modo normal limita a geometria ao espaço disponível, reservando primeiro barra e textos. Aumentar o ícone não redimensiona os demais elementos. Posição livre permite sobreposição deliberada. Confira a prévia antes de fechar. Na Wide, fundo, divisórias e pressionamento são comuns. Copiar estilo preserva IDs, ordem e legendas. As restaurações de aparência mantêm as seleções.
- **Aparência** oferece cor fixa, limites inclusivos ou interpolação linear entre 0 e 100. Somente as cores são interpoladas. A cor própria de cada elemento prevalece. Clique na amostra para abrir paleta, hexadecimal, saturação, brilho, matiz e alfa. Restaurar a cor volta à herança. Até oito cores recentes ficam no armazenamento local da origem do inspetor quando disponível. Outra porta do host pode ter outro histórico.
- **Fundo** permite gradiente direcional ou imagem com preenchimento, encaixe ou esticamento. O posicionamento percentual age no excesso ou nas margens. **Ícones** oferece biblioteca, ocultação ou imagem própria proporcional, com tingimento opcional. Use o slider ou o número. **Porcentagem** e **Texto** têm fontes, tamanho máximo, peso, alinhamento, cor e posição próprios. O Qt ajusta ao espaço disponível. Em conjuntos, o modo automático prioriza as linhas. Escolha um ícone específico para exibi-lo e habilite barras por componente se desejar.
- **Comportamento** permite carga opcional somente com informação atual explícita. Ghost e V9 Pro 2 nunca exibem carga. Nenhuma consulta física é disparada pelo plugin.
- **Imagens locais** aceitam PNG de até 4 MiB, 4096 por eixo e 12 milhões de pixels, ou SVG geométrico simples de até 256 KiB e 600 elementos, sem estilos, scripts, referências ou conteúdo externo. Exporte SVG complexo como PNG. O inspetor rasteriza em até 196 px para ícones ou 452 px para fundos. O plugin valida e guarda PNGs por SHA-256 em `$XDG_DATA_HOME/io.github.pedrinhofps.batterymonitor/images/` (padrão `~/.local/share/` como base). Apenas o identificador vai para o perfil. Mantenha essa pasta para reutilizar imagens. Restaurar estilos e remover o plugin não apaga os arquivos.

## Development / Desenvolvimento

From repository root / Na raiz do repositório

```sh
cmake -S plugins/taurilanzi -B build/plugin -DCMAKE_BUILD_TYPE=Release
cmake --build build/plugin -j4
python plugins/taurilanzi/scripts/package.py
python -m venv --system-site-packages build/m172-tools
build/m172-tools/bin/python -m pip install websockets==17.4 playwright==1.66.0
python plugins/taurilanzi/tests/verify_package.py
sh plugins/taurilanzi/tests/run.sh
sh plugins/taurilanzi/tests/webkit.sh
sh plugins/taurilanzi/tests/benchmark.sh
bash plugins/taurilanzi/tests/endurance.sh
```

Tests only / Apenas testes · dbus-python, PyGObject, dbus-run-session, /usr/lib/chromium/chromium (override / alternativa `CHROMIUM`), GdkPixbuf, GTK 3 Broadway, WebKit2GTK 4.1, DejaVu Serif, TAURILANZI_SOURCE → checkout 158e7f7. Output / Saída · build/evidence/m175-plugin/screens.
