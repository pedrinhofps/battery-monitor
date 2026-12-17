# Installation and updates / Instalação e atualizações

## English

Download both native packages and SHA256SUMS from [v1.2.0](https://github.com/pedrinhofps/battery-monitor/releases/tag/v1.2.0) into a new directory. Verify both before installing. For desktop only, omit the second package from the Pacman command. If Plasma is already installed as an add-on, upgrade both packages together.

```sh
sha256sum -c SHA256SUMS
sudo pacman -U ./battery-monitor-1.2.0-1-x86_64.pkg.tar.zst ./battery-monitor-plasma-1.2.0-1-x86_64.pkg.tar.zst
```

These are unsigned local packages for compatible, current Arch-based x86-64 systems. Checksums verify file integrity. Keep your package signature policy intact. Test platform was CachyOS with Qt 6.12.1 and Plasma 6.8.4. Use matching Qt and Plasma libraries. Build from source for other ABIs.

The base adds login autostart and three scoped udev rules for V9 Pro 2 and Ghost wireless/wired. Reconnect the receiver if permissions have not taken effect. Run as your normal user. Never grant access to all hidraw devices. For missing data, check service status in the desktop, device selection, Linux battery availability and the exact hardware revision.

Back up the battery-monitor folders under your XDG config and data directories before upgrading. Stop monitoring from the app and close the desktop. Install the matching pair, then sign out and back in to reload the panel bridge. To roll back, install both saved packages of the previous version together. To uninstall, remove the widget from the panel, stop monitoring and use `sudo pacman -R battery-monitor-plasma battery-monitor` (omit the add-on if absent). User settings remain.

## Português brasileiro

Baixe os dois pacotes nativos e SHA256SUMS da [v1.2.0](https://github.com/pedrinhofps/battery-monitor/releases/tag/v1.2.0) numa pasta nova. Confira os hashes e use os comandos acima. Para instalar apenas o desktop, omita o segundo pacote do comando do Pacman. Atualize em conjunto se já usa a extensão.

Pacotes locais sem assinatura para sistemas x86-64 compatíveis e atualizados da família Arch. Os hashes conferem a integridade. Mantenha a política de assinaturas do sistema. Plataforma de teste CachyOS com Qt 6.12.1 e Plasma 6.8.4. Use versões coerentes do Qt e Plasma. Para outra ABI, compile do código-fonte.

A base inclui início automático e três regras udev específicas para V9 Pro 2 e Ghost sem fio e com cabo. Reconecte o receptor se necessário. Use uma conta comum. Nunca libere todos os dispositivos hidraw. Se faltar uma leitura, confira o serviço no desktop, a seleção, os dados que o Linux fornece e a revisão exata.

Antes de atualizar, salve as pastas battery-monitor de configuração e dados XDG. Pare o monitoramento pelo aplicativo e feche a janela. Instale o par e entre novamente na sessão para recarregar a ponte. Para voltar, instale juntos os dois pacotes anteriores guardados. Para remover, retire o widget do painel, pare o serviço e use `sudo pacman -R battery-monitor-plasma battery-monitor` (omita a extensão se ausente). As preferências permanecem.

## Formats / Formatos

[Plugin 1.0.0](https://github.com/pedrinhofps/battery-monitor/releases/tag/taurilanzi-v1.0.0) · [Source / Código](https://github.com/pedrinhofps/battery-monitor) · AppImage withheld pending bundled notices, corresponding source and runtime relinking materials. / AppImage retido até completar avisos, fontes correspondentes e materiais de revinculação do runtime.
