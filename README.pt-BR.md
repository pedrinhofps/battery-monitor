<p align="center"><a href="README.md">English</a> · <a href="README.pt-BR.md">Português brasileiro</a></p>

<p align="center"><img src="packaging/battery-monitor.svg" width="80" alt="Battery Monitor"></p>
<h1 align="center">Battery Monitor</h1>
<p align="center"><strong>Seus periféricos. Suas baterias. Tudo em um só lugar.</strong><br>
Acompanhe periféricos sem fio e Bluetooth no Linux pelo desktop, painel do KDE Plasma ou teclas do Taurilanzi.</p>

<p align="center">
<a href="https://github.com/pedrinhofps/battery-monitor/releases/tag/v1.2.0"><img src="docs/assets/version.svg" alt="Desktop 1.2.0"></a>
<a href="https://github.com/pedrinhofps/battery-monitor/releases/tag/taurilanzi-v1.0.0"><img src="docs/assets/plugin.svg" alt="Plugin 1.0.0"></a>
<a href="LICENSE"><img src="docs/assets/license.svg" alt="MIT"></a>
</p>

<p align="center">
<img src="docs/assets/screenshots/pt-dark.png" alt="Tema escuro com dois dispositivos sem fio" width="65%">
<img src="docs/assets/screenshots/solid-wide-3.png" alt="Battery Dashboard" width="31%"><br>
<img src="docs/assets/screenshots/direct.png" alt="Plasma horizontal" width="172"> &nbsp; <img src="docs/assets/screenshots/compact.png" alt="Modo compacto" width="58">
</p>

<p align="center"><em>Interfaces reais com leituras simuladas. O inspetor do plugin está em português brasileiro.</em></p>

**[Baixar desktop e Plasma](https://github.com/pedrinhofps/battery-monitor/releases/tag/v1.2.0)** · **[Baixar plugin](https://github.com/pedrinhofps/battery-monitor/releases/tag/taurilanzi-v1.0.0)** · [Dispositivos](docs/DEVICE_COMPATIBILITY.md) · [Novidades](CHANGELOG.md)

## Desktop e notificações

Veja o que precisa de carga, ajuste o alerta de cada dispositivo e continue monitorando com a janela fechada. A falta de leitura é diferente de 0%. Se um receptor parar de responder, você pode manter o último valor e ver quando ficou desatualizado.

<img src="docs/assets/screenshots/pt-light.png" alt="Tema claro" width="53%"> <img src="docs/assets/screenshots/pt-group.png" alt="AirPods com níveis dos dois fones e do estojo" width="45%">

## Compatibilidade

| Dispositivo ou fonte | Evidência | O que esperar |
|---|---|---|
| MCHOSE V9 Pro 2 | Física | Nível sem fio e suspensão verificados. Carga ainda sem validação. |
| ATK Ghost Extreme+ | Física · experimental | USB e 2,4 GHz. Falhas sem fio podem durar vários ciclos. |
| BlueZ · UPower · Linux | Simulada | Requer nível numérico fornecido por serviço ativo ou driver. |
| AirPods Pro 3 | Simulada · experimental | Nível único do Linux ou componentes separados com BlueZ conectado e podsd opcional. |
| ATK/VXE, HyperX, Arctis, Corsair, HID++, Keychron, Lemokey, OpenRazer | Perfis específicos · experimentais | Somente simulação. Dependem de IDs, revisões, drivers e serviços opcionais específicos. |

A carga fica oculta nos dois modelos testados fisicamente. O acesso nativo a `373b:1216` está bloqueado. Consulte a [matriz de compatibilidade](docs/DEVICE_COMPATIBILITY.md) e as [referências dos protocolos](docs/COMPATIBILITY_REVIEW.md).

## Instalação

Em sistemas x86-64 compatíveis da família Arch, baixe os dois pacotes e SHA256SUMS da [v1.2.0](https://github.com/pedrinhofps/battery-monitor/releases/tag/v1.2.0). Execute na pasta de download. Pare se a verificação falhar.

```sh
sha256sum -c SHA256SUMS
sudo pacman -U ./battery-monitor-1.2.0-1-x86_64.pkg.tar.zst ./battery-monitor-plasma-1.2.0-1-x86_64.pkg.tar.zst
```

O segundo pacote é opcional. Atualize os dois juntos se usar o widget. A base inclui início automático e três regras udev específicas. Testado no CachyOS com Qt 6.12.1. O AppImage aguarda a conclusão da revisão de redistribuição. [Atualização, remoção e diagnóstico](docs/DISTRIBUTION.md)

## Primeiros passos

1. Abra o Battery Monitor como usuário comum. Inicie o monitoramento se o serviço estiver inativo.
2. Em **Configurações → Personalizar dispositivos**, altere nomes, ordem e ícones. Pressione Enter para salvar o nome ou a cor.
3. Escolha os alertas em **Notificações**. Fechar a janela normalmente mantém o serviço ativo. Parar o monitoramento afeta todos os clientes.

## KDE Plasma 6

No modo de edição do painel, escolha **Adicionar widgets → Battery Monitor**. Clique com o botão direito para ajustar dispositivos, ordem, espaçamento e modo direto ou compacto. Clique no ícone compacto para ver a lista. O widget segue os ícones do desktop e depende do serviço da sessão.

<img src="docs/assets/screenshots/popup.png" alt="Janela expandida do Plasma" width="414">

## Plugin Taurilanzi

Confira o hash do ZIP e importe o arquivo inteiro pelo instalador manual do fork compatível do Taurilanzi. **Device Battery** mostra uma seleção. **Battery Dashboard** reúne até três na Wide Key. Um grupo mantém separados os níveis dos dois fones e do estojo.

<img src="docs/assets/screenshots/solid-device.png" alt="Device Battery" width="21%"> <img src="docs/assets/screenshots/components.png" alt="Battery Dashboard · AirPods" width="49%">

D200 e D200X são alvos do manifesto. A saída no LCD físico e a persistência dos perfis continuam sem validação na 1.0.0. [Guia de instalação e personalização](plugins/taurilanzi/README.md)

<details>
<summary>Inspetor de propriedades, ajustes dos ícones e seletor de cores</summary>

<img src="docs/assets/screenshots/inspector-w.png" alt="Wide Key" width="32%"> <img src="docs/assets/screenshots/inspector-a.png" alt="Ajustes dos ícones" width="32%"> <img src="docs/assets/screenshots/picker.png" alt="Seletor de cores" width="32%">

</details>

## Coleções de ícones

| Outline | Solid |
|:---:|:---:|
| <img src="docs/assets/screenshots/wide-3.png" alt="Outline" width="390"> | <img src="docs/assets/screenshots/solid-wide-3.png" alt="Solid" width="390"> |

Alterne entre traços finos e oito formas preenchidas. Ajuste cor, opacidade e tamanho por dispositivo. Voltar a Outline recupera a imagem importada.

<details>
<summary>Personalização no desktop</summary>

<img src="docs/assets/screenshots/pt-preferences.png" alt="Personalizar dispositivos" width="640">

</details>

## Desempenho e arquitetura

Um núcleo C++20 independente de Qt agenda os dispositivos nativos selecionados a cada 10 segundos com até quatro workers. Um serviço de sessão compartilha leituras pelo D-Bus. O plugin reutiliza esses dados e evita renderizações repetidas.

| Medição | CPU | PSS | RSS |
|---|---:|---:|---:|
| Serviço 1.1.0 · dois receptores, janela fechada, 60 s | 0,300% | 4.007 KiB | 18.712 KiB |
| Plugin 1.0.0 · Wide × 3 em repouso simulado, 300 s | 0,00025% | 10.968 KiB | 47.916 KiB |

PSS divide páginas compartilhadas proporcionalmente. RSS conta cada página inteira. O serviço superou a meta de 0,1% de CPU. O Plasma reteve memória após ciclos do widget, com parte do aumento também presente no controle vazio. As amostras não medem consumo de energia. No M17.5 passaram 114/114 verificações automatizadas em cinco perfis.

[Medições](docs/PERFORMANCE.md) · [Arquitetura](docs/ARCHITECTURE.md) · [D-Bus API](docs/DBUS.md)

## Compilar do código-fonte

Use C++20, CMake 3.22+, Ninja, pkg-config, HIDAPI hidraw 0.15, Qt 6 Core, D-Bus, Quick, Quick Controls 2, SVG e Linguist Tools. Para compilar apenas o núcleo, acrescente `-DBUILD_DBUS_SERVICE=OFF -DBUILD_DESKTOP=OFF`.

```sh
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release
ctest --test-dir build/release --output-on-failure
```

Para uma prévia sem hardware, execute `./tools/run-demo.sh generic --language pt_BR`. Para monitoramento real, execute `./build/release/battery-monitor-service` e `./build/release/battery-monitor` em terminais separados.

## Contribuições e relatos

[Abrir uma issue](https://github.com/pedrinhofps/battery-monitor/issues/new/choose) · [Como contribuir](CONTRIBUTING.md) · [Segurança](SECURITY.md)

Remova credenciais, números de série, endereços Bluetooth e caminhos pessoais antes de compartilhar evidências.

## Licença e créditos

O trabalho próprio está sob a licença [MIT](LICENSE). Agradecemos aos colaboradores do mchosectl e do atk-control pela pesquisa dos protocolos. [Atribuições e termos das bibliotecas](THIRD_PARTY_NOTICES.md)
