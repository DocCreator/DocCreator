# DocCreator [![License: LGPL v3](https://img.shields.io/badge/License-LGPL%20v3-blue.svg)](https://www.gnu.org/licenses/lgpl-3.0) 
[![CI](https://github.com/DocCreator/DocCreator/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/DocCreator/DocCreator/actions/workflows/ci.yml)


 [DocCreator](https://doc-creator.labri.fr/) is an open source, cross-platform software allowing to generate synthetic document images and the accompanying groundtruth. Various degradation models can be applied on original document images to create virtually unlimited amounts of different images.

 Citation: if you use DocCreator in Reaserch work for publication, please cite:  
 **Journet, N.; Visani, M.; Mansencal, B.; Van-Cuong, K.; Billy, A.**  
 **DocCreator: A New Software for Creating Synthetic Ground-Truthed Document Images.**  
 **J. Imaging 2017, 3, 62.**   
 http://www.mdpi.com/2313-433X/3/4/62




## Dependencies

The program has the following dependencies :
* **OpenCV** (3.x, 4.x or 5.x)  
* **Qt 5 or 6**  
* **Tesseract** [optional] If Tesseract is not found on the system, it will be compiled from (provided) sources. 
However, you will need to have network access during the configuration step to download tessdata, tesseract languages data.
* **OSMesa** [optional] for OpenGL offscreen rendering for the 3D distortion model.
* **CMake** (3.18 or later) is used for compilation configuration. Qt 6 asks for a more recent one (3.25 for Qt 6.12), and says so, as does building tesseract from its sources (3.22).
* **Ninja** [optional]. On Windows in particular, it may be convenient to install ninja to build all from the command line. 
* **git** (1.6.5 or later) [for tesseract download from CMake]
* ***C++ compiler*** with C++17. This program should compile on linux (with gcc & clang), Mac OS (with clang) and Microsoft Windows 10 or 11 (with Visual Studio 2019, 2022 or 2026: Qt 6 needs 2019 or later).
It has been tested on Fedora (19->32), Ubuntu (14.04->24.04), Mac OS (10.9->10.15, and 27 on Apple silicon), Windows 10 and 11.


### Linux

On linux, your distribution may provide the binary packages for all required dependencies.

On Ubuntu (14.04 and above), you can install the required binary packages with the following command:  
`sudo apt-get install libopencv-dev qtbase5-dev qtdeclarative5-dev libqt5xmlpatterns5-dev cmake g++ git`  
You may also have to set Qt5 as default with:  
`sudo apt-get install qt5-default`  
On Ubuntu (22.04 and above), you can install the required binary packages with the following command:  
`sudo apt-get install libopencv-dev qt6-base-dev qt6-declarative-dev cmake g++ git`  
and, to use the tesseract of the distribution instead of building it:  
`sudo apt-get install libtesseract-dev libleptonica-dev tesseract-ocr-eng tesseract-ocr-fra`    


On Fedora (21 or 22), you can install the required binary packages with the following command as root:  
`yum install opencv-devel qt5-qtbase-devel qt5-qtxmlpatterns-devel cmake`  
On Fedora (23 and above), you can install the required binary packages with the following command as root for Qt5:   
`dnf install opencv-devel qt5-qtbase-devel qt5-qtxmlpatterns-devel cmake gcc-c++`  
or for Qt6:   
`sudo dnf install opencv-devel qt6-qtbase-devel cmake gcc-c++`  


To compile with clang on linux, pass `-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++` to cmake.
Clang uses the standard library of gcc (libstdc++) by default, as the libraries of the distribution do: libc++ is not needed (and tesseract, when it is built from sources, is built with the same standard library as DocCreator).

### CMake

On linux, CMake is often provided by the distribution.  
Binary packages of CMake last versions are available from https://cmake.org/download/  
**cmake must be in your PATH**. You should be able to print cmake version with the following commande: `cmake --version`

### Ninja

[Optionnal]  
Binary packages of Ninja are available from https://github.com/ninja-build/ninja/releases  
**ninja must be in your PATH**. You should be able to print ninja version with the following commande: `ninja --version`

 To add ninja to your path on Windows, you may open a cmd prompt "CMD.exe" with Administrator privileges (right click), and do:  
 `setx -m PATH "%PATH%;<PATH_to_ninja>"`  

 On macOS, you can install ninja with Homebrew (`brew install ninja`) or with pip (`pip3 install ninja`).
 The binary package (ninja-mac.zip) is also available from https://github.com/ninja-build/ninja/releases: copy the ninja executable to a directory in your PATH (for example /usr/local/bin).
 As it is downloaded from a browser, macOS may refuse to run it. You can then remove its quarantine attribute with:  
 `xattr -d com.apple.quarantine /usr/local/bin/ninja`

 For Ubuntu:
 `sudo apt-get install ninja-build`


### macOS

DocCreator builds on Intel and Apple silicon Macs with Apple clang. It is tested on macOS 27 (Apple silicon) with Qt 6.12 and OpenCV 5.1.0, and on macOS 15 by the continuous integration.
You need the Xcode command line tools (`xcode-select --install`) and CMake (see below).

#### With Homebrew

With [Homebrew](https://brew.sh/), you can install the dependencies with:  
`brew install cmake ninja qt opencv`  
and then pass `-DCMAKE_PREFIX_PATH=$(brew --prefix)` to cmake.

This is enough to build DocCreator, run its tests, and run it from its build or installation directory.
To make an application bundle (see "macOS application bundle" below), use Qt from its installer and OpenCV built from sources instead:
Homebrew installs each Qt module in its own prefix, which macdeployqt does not handle, and its OpenCV depends on many other libraries.

#### With the Qt installer and OpenCV from sources

Install Qt with the Qt installer (see "Qt" below), for example in `~/Qt/6.12.0/macos`.
Build OpenCV from sources (see "OpenCV from sources" below). With OpenCV 5, the following command configures a minimal version compatible with DocCreator:
```
cmake -S opencv-5.1.0 -B build-opencv -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=<OPENCV_PREFIX> -DBUILD_LIST=core,imgproc,imgcodecs,highgui,photo,geometry,videoio -DBUILD_DOCS=OFF -DBUILD_TESTS=OFF -DBUILD_PERF_TESTS=OFF -DBUILD_EXAMPLES=OFF -DBUILD_opencv_apps=OFF -DBUILD_JAVA=OFF -DWITH_CUDA=OFF -DWITH_FFMPEG=OFF -DWITH_OPENCL=OFF -DWITH_OPENEXR=OFF -DWITH_OPENJPEG=OFF -DWITH_JASPER=OFF -DWITH_WEBP=OFF -DWITH_AVIF=OFF -DWITH_EIGEN=OFF -DWITH_PROTOBUF=OFF -DWITH_VTK=OFF -DPYTHON3_EXECUTABLE="" -DPYTHON2_EXECUTABLE="" -DBUILD_ZLIB=ON -DBUILD_PNG=ON -DBUILD_JPEG=ON -DBUILD_TIFF=ON
cmake --build build-opencv
cmake --install build-opencv
```
The image formats are built from the sources of OpenCV, so that it does not depend on other libraries.
Then pass the two directories to cmake when configuring DocCreator:  
`-DCMAKE_PREFIX_PATH="<OPENCV_PREFIX>;$HOME/Qt/6.12.0/macos"`

#### Python bindings

To build the python bindings (`-DBUILD_PYTHON_WRAPPER=ON`) and run their tests, you need python 3 (from https://www.python.org/downloads/macos/ or Homebrew) with numpy, pytest, build, setuptools and wheel. For example, in a virtual environment:
```
python3 -m venv <VENV>
<VENV>/bin/pip install numpy pytest build setuptools wheel
```
and pass `-DPython_EXECUTABLE=<VENV>/bin/python` to cmake. (With `-c wrapper/python/build-constraints.txt`, pip installs the versions the wheels are built with.)


### Qt

On linux, it is recommanded to use packages provided by the distribution. See above for instructions.  
On Mac and Windows, the open source version of Qt may be installed with the Qt Download Installer, downloaded from
https://www.qt.io/download  
On Windows, you will have to choose the version to install according to the compiler that you use and the target architecture. 
For example, "MSVC 2022 64-bit" if you use Microsoft Visual Studio 2022 (or 2026) on a 64-bit processor.


### OpenCV from sources

You can also install OpenCV from sources (if it is not provided by your distribution or if you want a newer version for example).

OpenCV is also built with CMake.
You can use the following command to configure a *minimal* OpenCV version compatible with DocCreator:
```
cmake <PATH_TO_CMakeLists.txt> -DCMAKE_INSTALL_PREFIX=<INSTALL_PREFIX> -DBUILD_opencv_highgui=ON -DENABLE_FAST_MATH=ON -DBUILD_DOCS=OFF -DBUILD_PERF_TESTS=OFF -DBUILD_TESTS=OFF -DWITH_CUDA=OFF -DWITH_CUFFT=OFF -DWITH_FFMPEG=OFF -DWITH_GIGEAPI=OFF -DWITH_JASPER=OFF -DWITH_LIBV4L=OFF  -DWITH_MATLAB=OFF -DWITH_OPENCL=OFF -DWITH_OPENCLAMDBLAS=OFF -DWITH_OPENCLAMDFFT=OFF -DWITH_OPENEXR=OFF -DWITH_PVAPI=OFF -DWITH_V4L=OFF -DWITH_VTK=OFF -DWITH_WEBP=OFF -DWITH_1394=OFF -DBUILD_opencv_apps=OFF -DBUILD_opencv_calib3d=OFF -DBUILD_opencv_dnn=OFF -DBUILD_opencv_features2d=OFF -DBUILD_opencv_flann=OFF -DBUILD_opencv_ml=OFF -DBUILD_opencv_objdetect=OFF -DBUILD_opencv_shape=OFF -DBUILD_opencv_stitching=OFF -DBUILD_opencv_superres=OFF  -DBUILD_opencv_ts=OFF -DBUILD_opencv_video=OFF -DBUILD_opencv_videoio=ON -DBUILD_opencv_videostab=OFF -DBUILD_opencv_world=OFF -DBUILD_opencv_highgui=ON -DPYTHON2_EXECUTABLE="" -DPYTHON3_EXECUTABLE="" -DBUILD_opencv_python2=OFF -DBUILD_opencv_python3=OFF -DWITH_QUICKTIME=OFF -DHAVE_QTKIT=FALSE
```
with corrected <PATH_TO_CMakeLists.txt> and <INSTALL_PREFIX>.

 #### On Windows

Binaries for Visual Studio are available from [OpenCV github releases page](https://github.com/opencv/opencv/releases).
However, you can also build it with Visual Studio IDE or from the command line with ninja.

  ##### With IDE

CMake can generate a .sln solution file to open with Visual Studio.

First, open a "Developer Command Prompt" ("Developer Command Prompt for VS 2022" for example).  
`cd <OpenCV_SOURCES_DIRECTORY>`  
`mkdir build`  
`cd build`  

For Visual Studio 2022 x64, you can use the following command to generate a .sln file:
```
cmake <PATH_TO_CMakeLists.txt> -G "Visual Studio 17 2022" -A x64 -DCMAKE_INSTALL_PREFIX=<INSTALL_PREFIX> -DBUILD_opencv_highgui=ON -DENABLE_FAST_MATH=ON -DBUILD_DOCS=OFF -DBUILD_PERF_TESTS=OFF -DBUILD_TESTS=OFF -DWITH_CUDA=OFF -DWITH_CUFFT=OFF -DWITH_FFMPEG=OFF -DWITH_GIGEAPI=OFF -DWITH_JASPER=OFF -DWITH_LIBV4L=OFF  -DWITH_MATLAB=OFF -DWITH_OPENCL=OFF -DWITH_OPENCLAMDBLAS=OFF -DWITH_OPENCLAMDFFT=OFF -DWITH_OPENEXR=OFF -DWITH_PVAPI=OFF -DWITH_V4L=OFF -DWITH_VTK=OFF -DWITH_WEBP=OFF -DWITH_1394=OFF -DBUILD_opencv_apps=OFF -DBUILD_opencv_calib3d=OFF -DBUILD_opencv_dnn=OFF -DBUILD_opencv_features2d=OFF -DBUILD_opencv_flann=OFF -DBUILD_opencv_ml=OFF -DBUILD_opencv_objdetect=OFF -DBUILD_opencv_shape=OFF -DBUILD_opencv_stitching=OFF -DBUILD_opencv_superres=OFF -DBUILD_opencv_ts=OFF -DBUILD_opencv_video=OFF -DBUILD_opencv_videoio=ON -DBUILD_opencv_videostab=OFF -DBUILD_opencv_world=OFF -DBUILD_opencv_highgui=ON -DPYTHON2_EXECUTABLE="" -DPYTHON3_EXECUTABLE="" -DBUILD_opencv_python2=OFF -DBUILD_opencv_python3=OFF -DWITH_QUICKTIME=OFF -DHAVE_QTKIT=FALSE
```
Then open the .sln file with Visual Studio,
check that you have "Release" and "x64" for the "Solution configurations" and "Solution platforms" (comboboxes in the toolbar),
then go to the menu "Build" and do "Build solution".  
To install OpenCV in the target directory (<INSTALL_PREFIX>), in the "Solution explorer" (on the right), right click on "INSTALL" in CMakeTargets and choose "Build".
It will install OpenCV in <INSTALL_PREFIX>, and in particular .lib files and OpenCVConfig.cmake should be in <INSTALL_PREFIX>/x64/vc17/lib and .dll files should be in <INSTALL_PREFIX>/x64/vc17/bin.

  ##### With ninja

CMake can generate a ninja build. The whole compilation is done from the command line.

First, open a "Native Tools Command Prompt" ("x64 Native Tools Command Prompt for VS 2022" on x86-64 for example).  
`cd <OpenCV_SOURCES_DIRECTORY>`  
`mkdir build`  
`cd build`  
```
cmake <PATH_TO_CMakeLists.txt> -G "Ninja" -DCMAKE_INSTALL_PREFIX=<INSTALL_PREFIX> -DBUILD_opencv_highgui=ON -DENABLE_FAST_MATH=ON -DBUILD_DOCS=OFF -DBUILD_PERF_TESTS=OFF -DBUILD_TESTS=OFF -DWITH_CUDA=OFF -DWITH_CUFFT=OFF -DWITH_FFMPEG=OFF -DWITH_GIGEAPI=OFF -DWITH_JASPER=OFF -DWITH_LIBV4L=OFF  -DWITH_MATLAB=OFF -DWITH_OPENCL=OFF -DWITH_OPENCLAMDBLAS=OFF -DWITH_OPENCLAMDFFT=OFF -DWITH_OPENEXR=OFF -DWITH_PVAPI=OFF -DWITH_V4L=OFF -DWITH_VTK=OFF -DWITH_WEBP=OFF -DWITH_1394=OFF -DBUILD_opencv_apps=OFF -DBUILD_opencv_calib3d=OFF -DBUILD_opencv_dnn=OFF -DBUILD_opencv_features2d=OFF -DBUILD_opencv_flann=OFF -DBUILD_opencv_ml=OFF -DBUILD_opencv_objdetect=OFF -DBUILD_opencv_shape=OFF -DBUILD_opencv_stitching=OFF -DBUILD_opencv_superres=OFF -DBUILD_opencv_ts=OFF -DBUILD_opencv_video=OFF -DBUILD_opencv_videoio=ON -DBUILD_opencv_videostab=OFF -DBUILD_opencv_world=OFF -DBUILD_opencv_highgui=ON -DPYTHON2_EXECUTABLE="" -DPYTHON3_EXECUTABLE="" -DBUILD_opencv_python2=OFF -DBUILD_opencv_python3=OFF -DWITH_QUICKTIME=OFF -DHAVE_QTKIT=FALSE
```
then build with:  
`ninja`  
and install with:  
`ninja install`  

You then have to set the **OPENCV_DIR** environment variable for OpenCV to be found by CMake.   
You can open a cmd prompt "CMD.exe" with Administrator privileges (right click), and do:  
`setx -m OPENCV_DIR <INSTALL_PREFIX>`  


## Compilation

CMake is used for configuration & compilation.
The following commands allow to build DocCreator.

### Linux / macOS

On Linux and Mac, type the following commands from a terminal:  
`cd <DocCreatorDirectory>`  
`mkdir build`  
`cd build`  
`cmake .. -DCMAKE_INSTALL_PREFIX=<MyInstallationPrefix>`  
`make`  
`make install`  
You can also pass other options to cmake. See below.  

You can then launch the executable:  
`<MyInstallationPrefix>/bin/DocCreator`  

### macOS application bundle

On macOS, after `make install`, the configuration has written a script that makes an application bundle, DocCreator.app, and a disk image (dmg) with it.
From the build directory:  
`mkdir bundle`  
`cd bundle`  
`sh ../bundlers/mac/mac_bundle.sh "$PWD"`  
The application is in `bundle/application`, and the dmg in `bundle`: the directory given to the script (`<MyInstallationPrefix>/Bundle` without one).
macdeployqt copies Qt, OpenCV and the libraries they depend on in the application. The script then checks that the application only depends on the system and on itself, and stops otherwise: use Qt from its installer and OpenCV built from sources (see "macOS" above).
The script asks Finder to lay out the window of the dmg: macOS may ask you to allow your terminal to control Finder. If Finder cannot be controlled, the dmg is made without the layout, with a warning.

### Windows 

On Windows, with Visual Studio:  
First, open a "Developer Command Prompt" ("Developer Command Prompt for VS 2022" for example).
(you can check that OPENCV_DIR is correctly set by doing: `echo %OPENCV_DIR%`)
go to the source directory,  
`cd <DocCreatorDirectory>`  
`mkdir build`  
`cd build`  

 #### With IDE 

CMake can generate a .sln solution file to open with Visual Studio.
 
For Visual Studio 2019 (in "Developer Command Prompt for VS 2019"):
```
cmake .. -G "Visual Studio 16 2019" -A "x64" -DCMAKE_PREFIX_PATH=<QT_PATH> -DCMAKE_INSTALL_PREFIX=<MyInstallationPrefix>
```
or for Visual Studio 2022 (with CMake 3.21 or above, in "Developer Command Prompt for VS 2022"):
```
cmake .. -G "Visual Studio 17 2022" -A "x64" -DCMAKE_PREFIX_PATH=<QT_PATH> -DCMAKE_INSTALL_PREFIX=<MyInstallationPrefix>
```
or for Visual Studio 2026 (with CMake 4.2 or above):
```
cmake .. -G "Visual Studio 18 2026" -A "x64" -DCMAKE_PREFIX_PATH=<QT_PATH> -DCMAKE_INSTALL_PREFIX=<MyInstallationPrefix>
```
<QT_PATH> is the path to installed Qt configuration for this compiler. <QT_PATH> is for example `C:/Qt/6.8.3/msvc2022_64`.
The Debug configuration builds and links the Debug libraries of tesseract when it is built from sources.
You can also pass other options to cmake. See below.  

Then you can open the generated .sln file with Visual Studio.
Check that you have "Release" and "x64" for the "Solution configurations" and "Solution platforms" (comboboxes in the toolbar),
then go to the menu "Build" and do "Build solution".
To install DocCreator in the target directory (<MyInstallationPrefix>), in the "Solution explorer" (on the right), right click on "INSTALL" in CMakeTargets and choose "Build".

  #### With Ninja

CMake can generate a ninja build. The whole compilation is done from the command line.
```
cmake .. -G "Ninja" -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=<QT_PATH> -DCMAKE_INSTALL_PREFIX=<MyInstallationPrefix>
```
You can also pass other options to cmake. See below.  

then build with:  
`ninja`  
then install with:  
`ninja install`  

The installation also copies the DLLs of Qt (with windeployqt) and of OpenCV next to the program, in the installation prefix it is given (`cmake --install build --prefix <prefix>` works too).

You can then launch the executable:  
`<MyInstallationPrefix>/programs/DocCreator.exe`  
and check that the installation is complete (data, fonts, image formats, tesseract models) with:  
`<MyInstallationPrefix>/programs/DocCreator.exe --self-test > selftest.txt`  
which writes a report and exits with 0 when everything is there (the output has to be redirected on Windows, where the program has no console).

### Windows installer

With [NSIS](https://nsis.sourceforge.io) and after `ninja install`, the installer is made with:  
`makensis build\bundlers\win\DocCreator.nsi`  
It writes `DocCreator-<version>_setup.exe` in `build\bundlers\win`. When DocCreator is already installed, the installer asks whether to replace the installed version(s) (upgrade, the default) or to install side by side; each version then has its own folder, shortcuts and entry in "Apps & features". Silently (`/S`), it upgrades, unless `/SIDEBYSIDE` is given.  

### CMake options 

#### -DBUILD_ONLY_DEGRADATIONS=ON

When configuring DocCreator with cmake, you can pass the option -DBUILD_ONLY_DEGRADATIONS=ON to cmake. It will only build the degradation models library. It can be combined with -DBUILD_WITH_OSMESA=ON to have the 3D distortion model. It can also be combined with -DBUILD_OTHER_PROGS=ON and -DBUILD_OTHER_PROGS_3D=ON.

#### -DBUILD_WITH_OSMESA=ON

When configuring DocCreator with cmake, you can pass the option -DBUILD_WITH_OSMESA=ON to cmake. It will use OSMesa, through GLFW, to have OpenGL offscreeen rendering for the 3D distortion model. This way, the 3D distortion model could be used on a linux computer without any X11 server.
GLFW will be downloaded if this option is enabled. OSMesa library must already be installed.
On Ubuntu (16.04 and above), you can install OSMesa with the following command:
`sudo apt-get install libosmesa6-dev`  
On Fedora (30 and above), you can install OSMesa with the following command as root:
`dnf install mesa-libOSMesa-devel`

#### OSMesa from sources

 OSMesa is part of Mesa.

 To build Mesa from sources, python 3.5+, Meson, mako, and ninja are required.

 ##### On macOS

 Mesa 25.1 removed OSMesa: use a 24.x release, for example mesa-24.3.4.tar.xz, from https://archive.mesa3d.org/

 Install meson, mako and ninja with pip, for example in a virtual environment, and put its bin directory in your PATH:
 ```
python3 -m venv <VENV>
<VENV>/bin/pip install meson mako pyyaml packaging ninja
export PATH=<VENV>/bin:$PATH
 ```

 Then configure a software renderer (softpipe), without LLVM, and build:
 ```
tar xJf mesa-24.3.4.tar.xz
meson setup build-mesa mesa-24.3.4 --prefix=<MESA_PREFIX> --buildtype=release -Dosmesa=true -Dgallium-drivers=softpipe -Dvulkan-drivers= -Dplatforms= -Dglx=disabled -Degl=disabled -Dgbm=disabled -Dgles1=disabled -Dgles2=disabled -Dllvm=disabled -Dshared-glapi=enabled -Dvalgrind=disabled -Dlibunwind=disabled -Dzstd=disabled -Dexpat=disabled -Dbuild-tests=false
ninja -C build-mesa install
 ```

 When configuring DocCreator, pass the OSMesa location:
 ```
cmake .. -DBUILD_WITH_OSMESA=ON -DOSMESA_INCLUDE_DIR=<MESA_PREFIX>/include -DOSMESA_LIBRARY=<MESA_PREFIX>/lib/libOSMesa.dylib
 ```
 OSMesa is loaded when the program runs, by its name only (libOSMesa.8.dylib). If it is not installed in a standard path, add its directory to DYLD_LIBRARY_PATH, to run the program or the tests:
 ```
 export DYLD_LIBRARY_PATH=<MESA_PREFIX>/lib:$DYLD_LIBRARY_PATH
 ```



#### -DBUILD_OTHER_PROGS=ON

When configuring DocCreator with cmake, you can pass the option -DBUILD_OTHER_PROGS=ON to cmake. It will be build other example programs using DocCreator framework.  
In particular, it will build:  
	* **DocCreatorDegradator** that allows to apply degradation effects on all the images of a given directory and save produced images in a new directory. You can change the applied degradation effects in *tools/degradator.cpp*  
	* **DocCreatorMakeFont** that allows to create DocCreator *old-fonts* from existing (TrueType) fonts. You can save the produced files in *data/font* to use these fonts in DocCreator.  

#### -DBUILD_OTHER_PROGS_3D=ON

When configuring DocCreator with cmake, you can pass the option -DBUILD_OTHER_PROGS_3D=ON to cmake. It will be build other example programs using DocCreator 3D code.

#### -DBUILD_TESTING=ON

When configuring DocCreator with cmake, you can pass the option -DBUILD_TESTING=ON to cmake. It will be build degradations unit tests.

`ctest` runs them. Each one has a label, the name of its directory in tests/ in lower case (`ctest -L io` runs those of tests/IO), and a time limit, 600 s by default (`-DDOCCREATOR_TEST_TIMEOUT=<seconds>`). The test programs write their files in a directory of their own, made in the temporary directory of the system, and removed when they end.

#### -DBUILD_PYTHON_WRAPPER=ON

Builds the python module of the degradation library, and its wheel (cf wrapper/python/README.md, and wrapper/python/BUILD.txt for the manylinux wheels). It needs python 3 with numpy, build, setuptools and wheel; pass `-DPython_EXECUTABLE=<python>` to choose the interpreter.

#### -DDOCCREATOR_QT_VERSION=5 or 6

By default, Qt 6 is used when it is found (and then all of its modules must be there), and Qt 5 otherwise. 5 or 6 chooses the version.

#### -DBUILD_TESSERACT=ON

Builds leptonica and tesseract from their sources (cloned at the configuration), even when they are installed. They are built from sources anyway when they are not found, with the tesseract models downloaded in the tessdata directory of the build directory.

#### -DSANITIZER=address, undefined, address+undefined, thread or leak

With gcc or clang, builds everything with this sanitiser (cf cmake/sanitizers/README.txt).

#### -DBUILD_FUZZERS=ON

With clang, builds the libFuzzer targets of fuzz/.

#### -DENABLE_COVERAGE=ON

With -DBUILD_TESTING=ON, gcc and [gcovr](https://gcovr.com), the option -DENABLE_COVERAGE=ON instruments the build for gcov and adds a `coverage` target. It removes the counters of earlier runs, runs the tests, and writes a report in the build directory: `coverage/index.html` (browsable, line and branch coverage file by file), `coverage/coverage.txt` and `coverage/coverage.xml` (Cobertura, for CI services). It covers the code of the project, not the libraries it downloads nor the tests.

    cmake -S . -B buildcov -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DENABLE_COVERAGE=ON
    make -C buildcov -j8
    make -C buildcov coverage

Use a Debug build: optimisations move and merge code, and the lines counted are then not the lines written.

### Using the degradation library in another project

The degradation library can be installed, with its headers and a CMake package, and used by a C++ program outside this tree. For the library alone:

    cmake -S . -B builddeg -DBUILD_ONLY_DEGRADATIONS=ON -DCMAKE_INSTALL_PREFIX=/path/to/prefix
    cmake --build builddeg -j8
    cmake --install builddeg --component Degradations

The other project then needs only:

    find_package(DocCreator REQUIRED COMPONENTS Degradations)
    target_link_libraries(myprog PRIVATE DocCreator::Degradations)

configured with `-DCMAKE_PREFIX_PATH=/path/to/prefix`. Its sources include the headers as `<Degradations/...hpp>` (`<Degradations/Degradations.hpp>` for all of them); the package brings OpenCV and C++17 with it. tests/package is such a project.

The package is not made with `-DBUILD_WITH_OSMESA=ON`: the 3D distortion then needs libraries that are not installed.

## FAQ 

 See [FAQ.md](FAQ.md).

## Troubleshooting


* If you encounter a problem with Qt during the cmake process, pass the directory of your Qt installation to cmake.
  For example, on macOS:  
  `cmake .. -DCMAKE_PREFIX_PATH=$HOME/Qt/6.12.0/macos`  
  or, with Homebrew:  
  `cmake .. -DCMAKE_PREFIX_PATH=$(brew --prefix)`

* If you encounter a problem with OpenCV during the cmake process, you may have to specify the directory containing the file OpenCVConfig.cmake
 For example, on linux and macOS:    
 `OpenCV_DIR=/Users/XXX/tools/share/OpenCV cmake ..`
 or 
 `OpenCV_DIR=/Users/XXX/tools/share/opencv4 cmake ..`  
 On Windows, to set the OpenCV_DIR environment variable, you may open a cmd prompt "CMD.exe" with Administrator privileges (right click), and do:  
 `setx -m OPENCV_DIR <INSTALL_PREFIX>`  
 You will have to open a new terminal. You can print and check that the variable is correctly set with:  
 `echo %OpenCV_DIR%`  

* On Windows, if the compiler is not correctly found by cmake   
  you may have more informations in the file build/CMakeFiles/CMakeError.log  
  In particular, if ucrtd.lib is not found, you may have to install "Windows SDK".  
  Last version of Windows 10 SDK should be available from https://developer.microsoft.com/en-US/windows/downloads/windows-10-sdk
 (tested with version 10.0.15063.468).

* If CMake prints the following error:  
  "Found OpenCV Windows Pack but it has no binaries compatible with your configuration."  
  it may indicate that you have a mismatch between the architectures of OpenCV libs and your compiler.  
  For example, OpenCV libs may have been build for 64-bit architecture but your are trying to compile for 32-bit.
  On Windows with Visual Studio in particular, if you use a "Native Tools Command Prompt", check that it is for the correct architecture. For example "x64 Native Command Prompt" and not "x86 Native Command Prompt" for x86_64. 

* If CMake fails to download one of the dependencies and prints this kind of error:  
```
  error: downloading
  https://gitlab.com/libeigen/eigen/-/archive/3.3.7/eigen-3.3.7.tar.gz
  failed: status code=1 string="Unsupported protocol", log=Protocol "https"
  not supported or disabled in libcurl
```
 the problem seems to be that the CURL library shipped with CMake is not build with SSL support.
 You may have to compile CMake from sources enabling using a CURL library with SSL support.

* The project is compiled as C++17 (Qt 6 requires it): the compiler must support it (gcc 8, clang 7, Visual Studio 2019 or later).

* On Windows, if the program does not start from the installation directory, run `DocCreator.exe --self-test > selftest.txt` from there: the report says what is missing. The DLLs of Qt and OpenCV are copied by `cmake --install` (windeployqt must be found next to Qt, and OpenCV must be a shared library); a DLL missing from the system itself (the Visual C++ runtime) is installed with the "Microsoft Visual C++ Redistributable".


