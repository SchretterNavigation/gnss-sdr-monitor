[![License: GPL v3](https://img.shields.io/badge/License-GPL%20v3-blue.svg)](https://www.gnu.org/licenses/gpl-3.0)
[![GitLab Pipeline](https://gitlab.com/acebrianjuan/gnss-sdr-monitor/badges/master/pipeline.svg)](https://gitlab.com/acebrianjuan/gnss-sdr-monitor/pipelines)
[![Coverity Scan](https://scan.coverity.com/projects/19249/badge.svg)](https://scan.coverity.com/projects/acebrianjuan-gnss-sdr-monitor)

**Welcome to gnss-sdr-monitor!**

This program is a graphical user interface developed with [Qt](https://www.qt.io/) for monitoring the status of [GNSS-SDR](https://gnss-sdr.org) in real time.

> **About this fork**
>
> This is a fork of [acebrianjuan/gnss-sdr-monitor](https://github.com/acebrianjuan/gnss-sdr-monitor). It adds live **acquisition monitoring**: a time series of code delay and Doppler for one channel, plus a heatmap and a 3D surface of the full code-delay × Doppler search grid. See [Acquisition monitoring](#acquisition-monitoring).
>
> **The acquisition views need a modified GNSS-SDR.** They depend on features that upstream GNSS-SDR doesn't have: acquisition-only channels and streaming of the acquisition search grid. Use the `my_feature` branch of [SchretterNavigation/gnss-sdr](https://github.com/SchretterNavigation/gnss-sdr/tree/my_feature):
>
> ```bash
> git clone -b my_feature https://github.com/SchretterNavigation/gnss-sdr
> ```
>
> Then build it as described in the [GNSS-SDR build instructions](https://gnss-sdr.org/build-and-install/). Everything else in the monitor (channel table, map, altitude, DOP, telecommand) still works with upstream GNSS-SDR, but the acquisition docks will stay empty.

![](./screenshots/gnss-sdr-monitor.png)

<table style="width:100%">
  <tr>
    <td><img src="./screenshots/gnss-sdr-monitor_constellation.png"/></td>
    <td><img src="./screenshots/gnss-sdr-monitor_cn0.png"/></td>
    <td><img src="./screenshots/gnss-sdr-monitor_doppler.png"/></td>
  </tr>
</table>

## How to use gnss-sdr-monitor

This GUI is designed to receive real-time data from GNSS-SDR over the network either **locally** (GNSS-SDR and GUI instances running on the same machine) or **remotely** (GNSS-SDR and GUI instances running on different machines).

![gui-modes](https://user-images.githubusercontent.com/34104100/73607167-098e3a80-45b3-11ea-9ffc-7c509da325dd.png)

The data that is required by the GUI to work comes from GNSS-SDR via two serialization streams over UDP: the [**Monitor block streaming**](https://gnss-sdr.org/docs/sp-blocks/monitor/) and the [**PVT block streaming**](https://gnss-sdr.org/docs/sp-blocks/pvt/#custom-streaming), which are independent from each other and provide different kinds of information. In addition, the GUI provides a widget for communicating with the receiver interactive interface ([Telecommand via TCP/IP](https://gnss-sdr.org/docs/sp-blocks/global-parameters/#telecommand-via-tcpip)) by allowing you to send special commands to GNSS-SDR.

![GeneralBlockDiagram](https://user-images.githubusercontent.com/34104100/73399184-16770980-42e7-11ea-8f21-080d4f17244c.png)
<sup>Figure: GNSS-SDR general block diagram from the documentation page: <a href="https://gnss-sdr.org/docs/sp-blocks/">https://gnss-sdr.org/docs/sp-blocks/</a>. The Monitor block streaming and PVT block streaming are highlighted in red. The Telecommand module is highlighted in green. </sup>

Therefore, if you want to use the GUI, it is essential that _at least_ you **activate both serialization data streams in your GNSS-SDR receiver configuration file** by following these instructions:

In your configuration file, append the following lines to the `#PVT CONFIG#` section. Put the IP address of the machine where the GUI is running and choose a port number at your own discretion. I am using the loopback address and port 1111 as an example.

```
PVT.enable_monitor=true
PVT.monitor_client_addresses=127.0.0.1
PVT.monitor_udp_port=1111
```

This will activate the **serialized stream of PVT data** to the GUI, which will let you see the position reported by the receiver on a live map as well as a charts of the reported altitude and dilution of precision.

Next, add the following chunk in the `#MONITOR CONFIG#` section. Again, choose the IP address of the machine where the GUI is running and a port number that work best for you.

```
Monitor.enable_monitor=true
Monitor.decimation_factor=1
Monitor.client_addresses=127.0.0.1
Monitor.udp_port=1112
```

This will activate the **serialized stream of data from the Monitor block** to the GUI, which will let you see a table-like widget with the status of each channel accompanied by data readings of the acquisition and tracking stages.

Making sure that the GUI setup matches that of the GNSS-SDR configuration file is a critical step for the connection to work. In the menu bar of the GUI go to `Edit > Preferences`, and verify that the port numbers are correct.

<p align="center">
  <img src="https://user-images.githubusercontent.com/34104100/113182152-df85e600-9252-11eb-9138-cc8f4def2d41.png"/>
</p>

Finally, if you want to make use of the **Telecommand** functionality (which is something I would recommend), append the following lines to the `#GLOBAL OPTIONS#` section of the configuration file.

```
GNSS-SDR.telecommand_enabled=true
GNSS-SDR.telecommand_tcp_port=3333
```

And then enter the IP address and TCP port number in the widget.

<p align="center">
  <img src="https://user-images.githubusercontent.com/34104100/73596686-a950b780-4524-11ea-8873-1fb1e809efc8.png"/>
</p>

This will let you send commands to control the GNSS-SDR instance that you are monitoring with the GUI.

Once you complete these steps you are all set.

## Acquisition monitoring

> Requires the `my_feature` branch of [SchretterNavigation/gnss-sdr](https://github.com/SchretterNavigation/gnss-sdr/tree/my_feature). See the note at the top of this README.

Normally, a GNSS-SDR channel acquires a satellite once and then moves to tracking, so acquisition results only appear for a moment. This fork can dedicate a channel to **staying in acquisition**: it searches the same satellite again and again and streams every result to the monitor. Three docks show the results. Each can be toggled from the toolbar.

| Dock | What it shows | Data source |
|---|---|---|
| **Acquisition** | Code delay and Doppler of each search over time, for one selected channel. A spin box picks the channel. Code delay forms a sawtooth because of code Doppler; the Doppler itself changes slowly. | `AcquisitionMonitor.udp_port` (default **1235**) |
| **Acquisition Grid** | Heatmap of the full search grid for the latest search: code delay on x, Doppler on y, and colour as \|correlation\|² on a dB scale relative to the peak. A red ring marks the detected peak. The title shows PRN, peak position, test statistic, threshold and the detection result. | `AcquisitionMonitor.grid_udp_port` (default **1236**) |
| **Acquisition 3D** | The same grid as a rotatable 3D surface, with normalized \|correlation\|² as height. The floor is kept square, whatever the axis units. The detected peak is selected and labelled. Right-drag to rotate, scroll to zoom. | same as the heatmap |

<table style="width:100%">
  <tr>
    <td width="44%"><img src="./screenshots/acqHeatmap.png"/></td>
    <td width="56%"><img src="./screenshots/acqSurface.png"/></td>
  </tr>
</table>

<sup>Figure: The same search shown as a heatmap and as a 3D surface: GPS PRN 1 on channel 7 at t = 99.5 s, with the peak at code delay 1099 samples and Doppler 7250 Hz (test statistic 51.2 against a threshold of 39.2). The single sharp peak against a flat noise floor is what a successful acquisition looks like. The faint horizontal bands at fixed Doppler, which stretch across every delay, are energy that doesn't depend on code phase.</sup>

<p align="center">
  <img src="./screenshots/acqTimeSeries.png"/>
</p>

<sup>Figure: Acquisition time series for channel 7 over 100 s of signal. The code delay drifts steadily from about 1991 to 1097 samples. This is code Doppler: the satellite's motion compresses the received C/A code by the same fraction as the carrier. The Doppler rises slowly from about 7000 to 7250 Hz. Its jitter between neighbouring values comes from Doppler refinement between the 250 Hz search bins.</sup>

### GNSS-SDR configuration

Add these lines to your GNSS-SDR configuration file. This example dedicates channel 7 to GPS PRN 1, searching every 250 ms:

```ini
;######### DEDICATED ACQUISITION-ONLY CHANNEL ##########
Channel7.satellite=1
Channel7.acquisition_only=true
Channel7.acquisition_only_interval_ms=250
Acquisition_1C7.repeat_satellite=true

;######## ACQUISITION MONITOR CONFIG #########
AcquisitionMonitor.enable_monitor=true
AcquisitionMonitor.client_addresses=127.0.0.1
AcquisitionMonitor.udp_port=1235
AcquisitionMonitor.grid_udp_port=1236
AcquisitionMonitor.grid_delay_decimation=4
```

| Parameter | Meaning |
|---|---|
| `ChannelN.acquisition_only` | `true` keeps channel N in acquisition permanently. It never goes to tracking. |
| `ChannelN.acquisition_only_interval_ms` | Minimum time between searches, measured in signal time. `0` means back to back, which slows file processing a lot when `Acquisition_XX.blocking=true`. 250 ms is a good default. |
| `ChannelN.satellite` / `Acquisition_XXN.repeat_satellite` | Pin the channel to one PRN, and keep searching it after a failed search instead of moving to another satellite. |
| `AcquisitionMonitor.udp_port` | Port for per-search results (delay, Doppler). These are sent for **positive** acquisitions from every channel; the Acquisition dock filters by channel. |
| `AcquisitionMonitor.grid_udp_port` | Port for the search grid. Only acquisition-only channels send it. `0` (the default) disables it. |
| `AcquisitionMonitor.grid_delay_decimation` | Max-pools this many neighbouring code delays into one value before sending (default `4`). This keeps each grid of about 650 KB under the default Linux UDP receive buffer, and max-pooling keeps the correlation peak at full height. Use `8` if the 3D view feels slow. |

The grid is sent as one UDP datagram per Doppler row, using the `AcqGridRow` protobuf message in [`src/protobuf/acq_grid.proto`](src/protobuf/acq_grid.proto). The monitor reassembles the rows into a complete grid before drawing. The same `.proto` file must be used on both sides, so keep it identical to GNSS-SDR's `docs/protobuf/acq_grid.proto`.

### Monitor ports

The monitor listens on 1235 and 1236 by default. These two ports are not in the Preferences dialog yet. To change them, edit the `port_acquisition` and `port_acq_grid` keys in the `[Preferences_Dialog]` group of `gnss_sdr_monitor_settings.conf`.

## OpenStreetMap (OSM) with Qt

### Map tiles and API key

By default the map uses **Esri** tiles, which need no API key. To use **Thunderforest Atlas** tiles instead, you need a Thunderforest API key. The free "Hobby Project" tier is enough. Sign up or log in at [manage.thunderforest.com](https://manage.thunderforest.com/) to get one.

The key is **not** stored in the source code or in the settings `.conf` file. It lives in its own text file, so `.conf` files can be committed without exposing the key. Save it like this:

```bash
mkdir -p ~/.config/gnss-sdr-monitor
echo 'YOUR_THUNDERFOREST_KEY' > ~/.config/gnss-sdr-monitor/thunderforest.key
chmod 600 ~/.config/gnss-sdr-monitor/thunderforest.key
```

The file should contain only the key. Leading and trailing whitespace and newlines are ignored.

The key is looked up in this order:

1. The `THUNDERFOREST_API_KEY` environment variable, which is handy for a quick test: `THUNDERFOREST_API_KEY=... ./src/gnss-sdr-monitor`
2. The file set in **Edit > Preferences > Map API key file**. Only the file's *path* is saved in the settings `.conf`.
3. The default file, `~/.config/gnss-sdr-monitor/thunderforest.key`

If no key is found, the map falls back to Esri. If you change the key file in Preferences, the map reloads straight away.

**Never commit your key.** `*.key` files and a `secrets/` folder are listed in `.gitignore` in case you keep the key file inside the repository. Keeping it outside the repository, at the default location, is safer still.

### Qt Cache

Qt stores a cache of tiles for potential offline use in '~/.cache/QtLocation'

When a Thunderforest key is in use, the monitor uses its own tile cache at `~/.cache/gnss-sdr-monitor/tiles`. It also writes a private (owner-only) map provider file containing the key to `~/.cache/gnss-sdr-monitor/map_providers`. If the map still shows "API Key Required" tiles after you add a key, delete `~/.cache/gnss-sdr-monitor/` and restart the monitor.

## How to build gnss-sdr-monitor

### Install dependencies using software packages:

#### Debian / Ubuntu

If you are using Debian 10, Ubuntu 18.04 or above, this can be done by copying and pasting the following line in a terminal:

~~~~
$ sudo apt install build-essential cmake git libboost-dev libboost-system-dev \
       libprotobuf-dev protobuf-compiler qtbase5-dev qtdeclarative5-dev qtpositioning5-dev \
       libqt5charts5-dev libqt5datavisualization5-dev qml-module-qtquick2 qml-module-qtquick-controls2 \
       qml-module-qtquick-window2 qml-module-qtlocation qml-module-qtpositioning qml-module-qtquick-layouts
~~~~

`libqt5datavisualization5-dev` (Qt Data Visualization) is new in this fork. The Acquisition 3D view needs it. On other distributions, install the Qt 5 Data Visualization development package, for example `qt5-datavis3d` on Arch Linux or `qt5-qtdatavis3d-devel` on Fedora. The package lists below don't include it yet.

Once you have installed these packages, you can jump directly to [download the source code and build gnss-sdr-monitor](#download-and-build-linux).

#### Arch Linux

If you are using Arch Linux:

~~~~
$ pacman -S gcc make cmake git boost boost-libs protobuf qt5-base qt5-declarative qt5-location \
       qt5-charts qt5-quickcontrols2
~~~~

Once you have installed these packages, you can jump directly to [download the source code and build gnss-sdr-monitor](#download-and-build-linux).

#### CentOS

If you are using CentOS 7, you can install the dependencies via Extra Packages for Enterprise Linux ([EPEL](https://fedoraproject.org/wiki/EPEL)):

~~~~
$ sudo yum install wget
$ wget https://dl.fedoraproject.org/pub/epel/epel-release-latest-7.noarch.rpm
$ sudo rpm -Uvh epel-release-latest-7.noarch.rpm
$ sudo yum install gcc-c++ make cmake git boost-devel protobuf-devel protobuf-compiler \
       qt5-qtbase-devel qt5-qtdeclarative-devel qt5-qtlocation-devel qt5-qtcharts-devel \
       qt5-qtdeclarative-devel
~~~~

Once you have installed these packages, you can jump directly to [download the source code and build gnss-sdr-monitor](#download-and-build-linux).

#### Fedora

If you are using Fedora 28 or above, the required software dependencies can be installed by doing:

~~~~
$ sudo dnf install gcc-c++ make cmake git boost-devel protobuf-devel protobuf-compiler \
       qt5-qtbase-devel qt5-qtdeclarative-devel qt5-qtlocation-devel qt5-qtcharts-devel \
       qt5-qtdeclarative-devel
~~~~

Once you have installed these packages, you can jump directly to [download the source code and build gnss-sdr-monitor](#download-and-build-linux).

#### openSUSE

If you are using openSUSE Leap or openSUSE Tumbleweed:

~~~~
$ zypper install gcc-c++ cmake git boost-devel protobuf-devel libqt5-qtnetworkauth-devel \
       libQt5PrintSupport-devel libQt53DQuick-devel libqt5-qtlocation-devel libQt5Charts5-devel
~~~~

Once you have installed these packages, you can jump directly to [download the source code and build gnss-sdr-monitor](#download-and-build-linux).

### <a name="download-and-build-linux">Clone gnss-sdr-monitor Git repository</a>:

~~~~~~
$ git clone https://github.com/SchretterNavigation/gnss-sdr-monitor
~~~~~~

The original, without the acquisition views, is at [acebrianjuan/gnss-sdr-monitor](https://github.com/acebrianjuan/gnss-sdr-monitor).

### Build and install gnss-sdr-monitor:

~~~~~~
$ cd gnss-sdr-monitor/build
$ cmake ..
$ make
~~~~~~

This will create the `gnss-sdr-monitor` executable at the gnss-sdr-monitor/src directory. You can run it from that folder, but if you prefer to install `gnss-sdr-monitor` on your system and have it available anywhere else, do:

~~~~~~
$ sudo make install
~~~~~~

### Run gnss-sdr-monitor:

~~~~~~
$ cd src/
$ ./gnss-sdr-monitor
~~~~~~

## Known issues

### Qt 5 Data Visualization crashes under Wayland

On Wayland desktop sessions (the default on recent Ubuntu and Fedora), Qt 5's Data Visualization module, which draws the **Acquisition 3D** view, fails to create its OpenGL context when Qt uses its Wayland backend. It reports no error. Instead, the monitor **segfaults at startup** inside `Q3DSurface::addSeries()`.

To avoid this, `main.cpp` makes the monitor use the X11 backend (`xcb`) by default, which runs through XWayland. You don't need to do anything; it just works on a normal desktop. If you set the `QT_QPA_PLATFORM` environment variable yourself, your choice takes precedence. For example:

~~~~~~
$ QT_QPA_PLATFORM=wayland ./gnss-sdr-monitor    # force native Wayland (the 3D view will crash on affected systems)
$ QT_QPA_PLATFORM=offscreen ./gnss-sdr-monitor  # headless testing (the 3D view needs a real OpenGL display)
~~~~~~

If you ever see `could not connect to display` with the `xcb` backend, check that XWayland is running and that `DISPLAY` (and, if needed, `XAUTHORITY`) are set in your environment.

### Running from the VS Code snap terminal

The snap version of VS Code passes its own library paths (`GTK_PATH`, `LOCPATH`, `/snap/core20/...`) to programs started from its integrated terminal. If the monitor fails strangely from there but works from a normal terminal, this is the likely reason. Run it from a regular terminal, or install VS Code from the `.deb` package instead of the snap.

