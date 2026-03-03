## Proxy Audio Driver

NOTE: This is my attempt to update this project to support macOS 26 and fix the issue where audio would cut out after a few hours of use.  The previous fix was to open the ProxyAudioDevice app and toggle the buffer size. This would immediatly bring the audio back.  I used XCode 26.3 and Claude Code to implement the fixes. I also updated several deprecated class names (no functional change) and added the version number to the top right of App UI so I knew which version I was working in.  I updated this version to 1.26.0 to reflect my efforts to get this working in macOS 26. I would submit this back to the original authors project as a pull request but It doesnt seem like he had the same issues and is not really working on pull requests (although remains very responsive). Thank you to @briankendall for the work on this.  I was tired of using SoundSource (which I paid for many years) just to solve this issue and watching it consume almost 1GB of RAM. This is a much simpler solution to gaining audo control of my PreSonos revelator IO24. 

A HAL virtual audio driver for macOS that sends all output to another audio device. Its main purpose is to make it possible to use macOS's system volume controls, such as the volume menu bar icon or volume keyboard keys, to change the volume of external audio interfaces that don't allow it. It might be useful for something else, too.

### Installation

#### Install with a package manager

[![Packaging status on repology](https://repology.org/badge/vertical-allrepos/proxy-audio-device.svg)](https://repology.org/project/proxy-audio-device/versions)

Install [proxy-audio-device with Homebrew with `brew`](https://formulae.brew.sh/cask/proxy-audio-device):

    brew install --cask proxy-audio-device

_or_ [proxy-audio-device on macports with `port`](https://ports.macports.org/port/proxy-audio-device/):

    sudo port install proxy-audio-device

Run the _Proxy Audio Device Settings_ app to configure your new audio device.

#### Manual installation

1. Download the latest release from this GitHub repository

2. Create the directory `HAL` if it does not exist. Open a terminal window, execute the following command and enter your administrator password when prompted:

        sudo mkdir /Library/Audio/Plug-Ins/HAL

3. Move the directory `ProxyAudioDriver.driver` to `/Library/Audio/Plug-Ins/HAL` and assign it the correct owner. Execute in the root directory of the unzipped file:

        sudo mv ./ProxyAudioDevice.driver /Library/Audio/Plug-Ins/HAL/
        sudo chown -R root:wheel /Library/Audio/Plug-Ins/HAL/ProxyAudioDevice.driver

4. Either reboot your system or reboot Core Audio by executing the following command:

        # macOS <= 13
        sudo launchctl kickstart -k system/com.apple.audio.coreaudiod
   
        # macOS >= 14.4
        sudo killall coreaudiod

6. Run Proxy Audio Device Settings to configure the proxy output device's name, which output device the driver will proxy to, and how large you want its audio buffer to be.

### Uninstallation

1. Open a terminal window and execute the following command:

        sudo rm -rf /Library/Audio/Plug-Ins/HAL/ProxyAudioDevice.driver

2. Either reboot your system or reboot Core Audio by executing the following command:

        # macOS <= 13
        sudo launchctl kickstart -k system/com.apple.audio.coreaudiod
   
        # macOS >= 14.4
        sudo killall coreaudiod

### Building

Clone the repo, open the Xcode project and build the driver and the settings application. Then follow the above installation instructions to install it.


### Issues

If you make the audio buffer too small then the driver will introduce pops, crackles, or distortion. If you notice that then try increasing the buffer size.


### Possible Future Work

- Indicator in the settings app for when the proxy audio device overruns its buffer and causes audio artifacts
- Proxying more than two channels of audio
- Ability to increase the number of proxy devices
