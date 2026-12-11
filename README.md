# TestTool

TSM 계열 카메라의 RTSP 영상을 확인하고, TCP 또는 Serial 명령으로 렌즈와 영상 설정을 제어하는 Windows용 Qt 데스크톱 도구입니다. 이 문서는 현재 소스 코드에 구현된 기능을 기준으로 작성한 사용 매뉴얼입니다.

## 목차

- [주요 기능](#주요-기능)
- [빌드 및 실행](#빌드-및-실행)
- [빠른 시작](#빠른-시작)
- [사용 매뉴얼](#사용-매뉴얼)
- [연결 프로필과 데이터 경로](#연결-프로필과-데이터-경로)
- [문제 해결](#문제-해결)
- [개발 참고](#개발-참고)

## 주요 기능

- RTSP 영상 재생: FFmpeg 디코딩, 원본 종횡비 유지, RTSP over TCP 사용
- 명령 통신: TCP 또는 Serial
- 렌즈 제어: Zoom In/Out, Focus Far/Near, Auto Focus, 절대 위치 이동, 속도 설정
- 디지털 줌: 1배~8배 범위에서 버튼으로 조정
- 영상 설정: 보정 모드, 컬러 팔레트, Mirror/Flip, DIS, 밝기·대비·감마·디테일·노이즈 감소
- 카메라 정보 조회: 알람, 동작 상태, 온도, 식별 정보, 펌웨어 버전
- 카메라 설정 저장, 재부팅, 초기화 후 재부팅
- 모델별 연결 프로필 로드 및 Windows DPAPI를 이용한 계정 정보 저장

현재 화면의 상·하·좌·우 방향 버튼에는 제어 명령이 연결되어 있지 않습니다. 캡처·녹화는 저장 폴더만 준비되어 있으며 실행 기능은 구현되어 있지 않습니다. 실제 지원 기능은 연결한 카메라와 렌즈에 따라 달라집니다.

## 빌드 및 실행

### 준비 사항

| 항목 | 요구 사항 |
| --- | --- |
| 운영체제 | Windows. 계정 정보 저장에 Windows DPAPI를 사용합니다. |
| 컴파일러 | C++17 지원 컴파일러 및 해당 컴파일러용 Qt Kit |
| CMake | 3.19 이상 |
| Qt | 6.5 이상, Core / Widgets / Svg / Network / SerialPort 모듈 |
| FFmpeg | 현재 CMake에 지정된 FFmpeg 7.1 개발 라이브러리와 런타임 DLL |
| 카메라 | RTSP 스트림 및 프로젝트의 TSM 명령 프로토콜을 지원하는 장비 |

FFmpeg 기본 경로는 다음과 같습니다.

```text
Lib/FFmpeg/FFmpeg-release-7.1/msvc/ffmpeg-lgpl/
├── include/
└── bin/
    ├── avformat.lib
    ├── avcodec.lib
    ├── avutil.lib
    ├── swscale.lib
    └── *.dll
```

`Lib/FFmpeg/`는 Git 제외 대상이므로 별도로 준비해야 합니다. 다른 위치를 사용하려면 `CMakeLists.txt`의 `FFMPEG_ROOT`를 수정합니다. 현재 설정은 `bin/*.lib`를 직접 참조하므로 Qt, 컴파일러, FFmpeg의 아키텍처와 링크 호환성을 확인해야 합니다.

### IDE에서 빌드

1. CLion 또는 Qt Creator에서 루트의 `CMakeLists.txt`를 엽니다.
2. Qt 6 Kit와 컴파일러를 선택합니다.
3. Qt를 찾지 못하면 CMake 옵션에 `-DCMAKE_PREFIX_PATH=<Qt Kit 경로>`를 지정합니다.
4. `TestTool` 타깃을 빌드하고 실행합니다.

### 명령줄에서 빌드

아래는 PowerShell에서 Qt Kit와 Ninja를 사용하는 예시입니다. Qt Kit 경로는 설치 환경에 맞게 바꾸고, 해당 컴파일러와 Ninja가 실행 가능한 환경에서 사용합니다.

```powershell
cmake -S . -B build/manual -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="C:/Qt/<version>/<kit>"
cmake --build build/manual --target TestTool
./build/manual/TestTool.exe
```

Windows 빌드 후에는 `windeployqt`로 Qt 및 컴파일러 런타임을 배치하고, FFmpeg DLL을 실행 파일 옆으로 복사합니다. 실행 파일을 다른 폴더로 옮길 때는 배포된 DLL과 `platforms` 등 플러그인 폴더도 함께 복사합니다.

### 다른 PC에 배포할 설치 EXE 만들기

개발 PC에서 `Batch\build.bat`를 실행하고 다음 메뉴를 선택합니다. 받는 사람은 생성된 **Setup EXE 파일 하나**를 실행하면 됩니다. Qt, Visual Studio, CMake를 별도로 설치할 필요가 없습니다.

| 메뉴 | 설치 시 권한 | 기본 설치 위치 | 런타임 처리 |
| --- | --- | --- | --- |
| `7` 관리자용 | UAC에서 관리자 권한 승인 필요 | `C:\TestTool` (Windows 시스템 드라이브 기준) | MSVC 빌드는 VC++ x64 재배포 패키지를 동봉하고, 없거나 오래된 경우 자동 설치 |
| `8` 일반 사용자용 | 관리자 권한 요청 없음 | `%LOCALAPPDATA%\Programs\TestTool` | MSVC 빌드는 필요한 CRT DLL을 앱 폴더에 동봉하여 별도 설치 없이 실행 |

`7` 또는 `8`을 선택한 다음 패키징할 빌드 번호를 선택합니다. 두 메뉴 모두 Release 빌드만 허용하며, 빌드 번호를 입력하지 않으면 `1`번(Qt 6.10.3 MinGW Release)을 사용합니다. MinGW 빌드는 두 모드 모두 MinGW 런타임 DLL을 동봉합니다. 관리자용에서 UAC를 취소하면 설치가 취소되므로, 관리자 권한을 사용할 수 없는 PC에는 `8`로 만든 파일을 전달합니다. 기존 `I` / `U` 명령도 각각 `7` / `8`의 별칭으로 사용할 수 있습니다.

```bat
Batch\build.bat 7 5
Batch\build.bat 8 5
```

위 예시는 Qt 6.5.3 MSVC Release 빌드를 사용합니다. 빌드 조합과 도구 경로는 `Batch\build.bat` 상단에서 확인할 수 있습니다. 설치 프로그램 컴파일에는 개발 PC에 **Inno Setup 6.3 이상**이 필요하며, 없으면 배치에서 설치 여부를 묻습니다. 별도 위치의 컴파일러는 `ISCC_EXE` 환경 변수로 지정할 수 있습니다. MSVC 배포에는 Visual Studio C++ 빌드 도구와 해당 도구의 재배포 파일이 필요합니다.

생성 파일은 `dist\TestTool_Setup_Admin_<날짜>.exe` 또는 `dist\TestTool_Setup_User_<날짜>.exe`입니다. 같은 날짜에 같은 모드로 다시 만들면 덮어씁니다. Qt 플러그인, FFmpeg DLL, 필요한 컴파일러 런타임이 설치 EXE에 포함됩니다. 개발 PC의 설정·계정·녹화 데이터는 포함하지 않습니다. **빌드 폴더의 `TestTool.exe`만 복사해서 전달하지 마세요.**

관리자용 VC++ 런타임 설치가 실패하면 앱 설치를 중단하고 오류 코드를 표시합니다. 재부팅이 필요한 경우에는 재부팅을 안내하고 설치 직후 앱 실행을 생략합니다.

앱의 기존 경로 검사는 설치 경로를 선택하는 기능이 아니라 **데이터 저장 경로**를 선택하는 기능입니다. 설치 폴더의 `Data`에 쓸 수 있으면 그곳을 사용하고, 그렇지 않으면 사용자 AppData를 사용합니다. 기존 AppData 설정(`Config/models.json`)이 있으면 기존 데이터를 계속 사용합니다. 관리자용 설치는 일반 사용자도 `{설치 폴더}\Data`에 쓸 수 있도록 권한을 설정합니다.

## 빠른 시작

1. 카메라 전원을 켜고 PC에서 카메라 IP에 접근할 수 있도록 네트워크를 설정합니다.
2. `TestTool.exe`를 실행합니다. 최초 실행 시 기본 `Test` 프로필과 데이터 폴더가 생성됩니다.
3. `Camera/Model`에서 모델을 선택하고 IP, ID, PW, CMD Port 또는 COM Port를 확인합니다.
4. `Connect`를 누릅니다. RTSP 영상과 명령 연결이 함께 시작됩니다.
5. 로그의 `CMD connected.`와 영상 표시를 각각 확인합니다. 명령 연결이 성공하면 `Zoom / Focus` 제어 영역이 활성화됩니다.
6. 줌·초점과 영상 설정을 조정합니다. 카메라에 설정을 저장하려면 제어 영역의 `Save`를 누릅니다.
7. 사용을 마치면 `Disconnect`를 누릅니다.

기본 프로필은 아래 값을 사용합니다. 실제 장비 설정에 맞게 변경하세요.

| 항목 | 기본값 |
| --- | --- |
| Model | `Test` |
| IP | `192.168.10.3` |
| ID / PW | `root` / `root` |
| 명령 방식 | `tcp` |
| CMD Port | `31000` |
| COM Port | `COM1` |
| RTSP URL | `rtsp://{ip}:554/cam0_0` |

## 사용 매뉴얼

### 1. 카메라 연결 및 해제

| 화면 항목 | 사용 방법 |
| --- | --- |
| Model | 저장된 연결 프로필 선택. 모델을 바꾸면 기존 명령·영상 연결이 해제됩니다. |
| IP | TCP 명령 접속 주소. RTSP URL에 `{ip}`가 있으면 이 값으로 치환됩니다. |
| ID / PW | RTSP 인증 계정. URL에 직접 계정을 넣지 않고 이 입력란을 사용합니다. |
| CMD Port | TCP 명령 포트. 입력 범위는 1~65535입니다. |
| COM Port | Serial 명령 연결에 사용할 포트 이름. 예: `COM3` |
| Connect / Disconnect | 영상·명령 연결 시작 / 해제 |

명령 방식은 프로필의 `transMeth` 값(`tcp` 또는 `serial`)으로 결정됩니다. 현재 화면에는 통신 방식 선택기와 RTSP URL 편집기가 없습니다. Serial은 **57600 baud, 8 data bits, no parity, 1 stop bit, no flow control**로 연결하며, 영상은 Serial 사용 시에도 RTSP 네트워크 연결을 사용합니다.

연결 성공 시 렌즈 위치·속도, 렌즈 이동 한계, 카메라 정보, 영상 설정을 자동으로 요청합니다. 화면 입력값 변경은 현재 연결에 사용되며, PC의 프로필 파일에 자동 저장되지 않습니다.

### 2. 줌·초점 버튼

| 버튼 | 동작 |
| --- | --- |
| Zoom In | 누르는 동안 망원 방향 이동 |
| Zoom Out | 누르는 동안 광각 방향 이동 |
| Focus Far | 누르는 동안 원거리 초점 방향 이동 |
| Focus Near | 누르는 동안 근거리 초점 방향 이동 |
| 중앙 Auto Focus | 자동 초점 명령 1회 전송 |

수동 이동 버튼을 놓으면 정지 명령과 현재 위치 조회를 전송합니다. 창 비활성화·숨김·종료 시에도 진행 중인 버튼 이동의 정지를 요청합니다. 동시에 여러 이동 버튼을 누르면 먼저 시작된 동작을 유지합니다.

### 3. 절대 위치와 속도 입력

`Zoom` 또는 `Focus` 행의 입력란에 정수를 입력한 뒤 **Enter**를 눌러 적용합니다. 입력만으로 명령이 전송되지는 않습니다.

| 항목 | 범위 및 의미 |
| --- | --- |
| POS. | 절대 위치 값. 0~65535 중 카메라에서 수신한 해당 렌즈의 최소·최대 위치 이내 |
| SPD. | 이동 속도 코드 0~4 |

예를 들어 Zoom `POS.`에 목표 위치를 입력하고 Enter를 누르면 해당 위치로 이동하도록 요청합니다. 범위를 벗어나거나 정수가 아닌 입력은 전송되지 않으며 별도 오류 팝업은 표시되지 않습니다.

속도 적용 시에는 마지막 수신 위치를 포함한 절대 이동 명령을 전송하므로, 연결 후 위치·속도 응답이 표시된 다음 조작하세요. 위치 조회 응답으로 표시값을 갱신하지만, 포커스가 있고 수정 중인 입력란은 덮어쓰지 않습니다.

### 4. 디지털 줌

렌즈 위치 입력란 아래의 디지털 줌 버튼을 클릭하면 배율이 1배씩 증가·감소합니다. 범위는 1배~8배이며 표시창은 읽기 전용입니다. 카메라에서 읽은 배율에 소수 부분이 있으면 그 값에 1배씩 더하거나 뺍니다.

버튼 적용 후 표시값은 전송 큐 등록 성공 시 갱신됩니다. 실제 카메라 설정은 영상 설정 `Refresh`로 다시 확인할 수 있습니다.

### 5. 영상 설정

연결된 상태에서 콤보박스·스위치·슬라이더를 조작하면 해당 설정 명령이 바로 전송됩니다.

| 항목 | 선택값 / 범위 | 설명 |
| --- | --- | --- |
| Cali.Mode | Manual / Auto / Interval | 보정 모드. Interval 선택 시 현재 구현은 60초를 전송합니다. |
| Image Mode | White Hot, Black Hot, Red Hot, Ironbow, Rainbow, Night, Medical | 영상 컬러 팔레트 |
| Mirror | OFF / ON | 좌우 반전 |
| Flip | OFF / ON | 상하 반전 |
| DIS | OFF / ON | 디지털 영상 안정화 |
| BRT. | 0~10 | 밝기 |
| CONT. | 0~10 | 대비 |
| Gamma | 0~10 | 감마 |
| Detail EN. | 0~10 | 디테일 강조 |
| 2D NR | 0~10 | 2D 노이즈 감소 |
| 3D NR | 0~10 | 3D 노이즈 감소 |

`Manual` 선택은 보정 모드를 변경합니다. 별도로 수동 보정을 실행하는 버튼은 현재 화면에 없습니다.

### 6. Refresh / Save / Rebooting / Init

| 제어 영역 버튼 | 동작 |
| --- | --- |
| Refresh | 카메라 영상 설정을 다시 읽어 콤보박스·스위치·슬라이더·디지털 줌 표시를 갱신 |
| Save | 카메라 파라미터 저장 명령 전송 |
| Rebooting | 카메라 재부팅 명령 전송 |
| Init | 카메라 초기화 후 재부팅 명령 전송 |

`Save`는 카메라에 저장을 요청하는 기능이며 PC의 `models.json`을 저장하지 않습니다. 재부팅 전 변경한 설정을 보관하려면 먼저 `Save`를 사용하고 카메라 응답을 확인하세요.

**`Init`는 카메라 설정을 초기화하고 재부팅하는 동작입니다. 현재 추가 확인창 없이 명령이 전송되므로 초기화가 필요한 경우에만 사용하세요.**

재부팅·초기화 요청 후 명령 연결 해제가 감지되면 5초 뒤 재연결을 한 번 시도합니다. 장비 부팅이 더 오래 걸리거나 초기화로 접속 정보가 바뀐 경우에는 설정을 확인한 뒤 수동으로 연결합니다. 부팅 완료 상태를 수신하면 카메라 정보와 영상 설정을 다시 요청합니다.

### 7. Camera Data

| 항목 | 표시 내용 |
| --- | --- |
| Alarm | Detector, Lens, ISP, Auto Focus, Fan 상태 |
| Status | Boot, NUC, Auto Focus, Lens, Save, Initialize 동작 상태 |
| Temperature | System, Detector, Lens 온도(°C) |
| Identification | 검출기·렌즈 식별 정보 |
| Version 1 | Boot / App 버전 및 날짜 |
| Version 2 | ISP 버전 및 날짜 |

`Camera Data` 안의 `Refresh`는 일반 카메라 정보 전체를 요청합니다. 영상 설정 영역의 `Refresh`와 조회 대상이 다릅니다. 수신한 값에 마우스를 올리면 해석된 내용과 원본 DATA를 툴팁으로 볼 수 있습니다.

`Hide Camera Data` / `Show Camera Data` 버튼으로 정보 영역을 접거나 펼칩니다. 고정 렌즈는 장비 규격에 따라 Lens Fault 또는 Auto Focus Unavailable을 보고할 수 있습니다.

### 8. 로그 확인

- `CMD connected.` / `CMD disconnected.`: 명령 연결 상태
- `CMD error:`: TCP 또는 Serial 통신 오류
- `CMD packet error:`: 수신 패킷 검증 오류
- `RTSP error:`: 영상 연결·디코딩 오류
- `CMD 0x....: OK`: 해당 명령에 대한 카메라 처리 결과
- `TX queued`: 전송 큐 등록 결과. 장비의 실행 완료는 카메라 응답과 실제 상태로 확인합니다.

패킷의 원시 `TX` / `RX` 바이트와 일부 영상 설정 전송 로그는 콘솔 또는 IDE 실행 로그에 출력됩니다.

## 연결 프로필과 데이터 경로

기본 데이터 루트는 실행 파일 옆의 `Data` 폴더입니다. 해당 위치에 쓸 수 없으면 Qt의 사용자별 로컬 데이터 경로(일반적으로 `%LOCALAPPDATA%/TBT/TestTool`)를 사용합니다. 사용자별 경로에 이미 `Config/models.json`이 있으면 그 경로를 우선 사용합니다.

```text
<데이터 루트>/
├── Config/
│   └── models.json
├── Captures/
└── Recordings/
```

현재 모델을 추가·삭제하거나 연결 프로필을 저장하는 UI는 없습니다. 기본 파일은 최초 실행 시 생성되며, 프로필 파일을 수정한 뒤에는 프로그램을 다시 실행해야 합니다.

프로필을 수정하려면 프로그램을 종료하고 파일을 백업한 다음, 모델 객체의 `ip`, `transMeth`, `portNo`(정수), `comPort`, `rtspUrl`을 변경합니다. RTSP URL에는 `rtsp://{ip}:554/cam0_0`처럼 `{ip}` 치환자를 사용할 수 있습니다. 프로필을 추가할 때는 기존 모델 객체를 복사해 `models` 아래에 새 모델 이름으로 추가할 수 있으며, 복사한 계정도 함께 사용됩니다.

`credentials`는 ID/PW를 Windows 사용자 범위 DPAPI로 암호화한 Base64 데이터이며 `credentialsEncoding`은 `dpapi-user-v1`입니다. 두 필드는 그대로 유지해야 합니다. 평문 ID/PW 필드를 추가해도 계정이 변경되지 않습니다. 현재 실행에서 다른 계정을 사용하려면 화면의 ID/PW를 변경합니다. 변경 계정을 영구 저장하는 UI는 아직 없습니다.

다른 PC나 Windows 사용자로 프로필을 복사하면 계정 복호화가 실패할 수 있습니다. 이 경우 기존 파일을 백업하고 이름을 바꾼 뒤 재실행하면 기본 프로필을 새로 생성할 수 있습니다. 계정 정보가 들어 있는 `models.json`은 저장소에 커밋하지 마세요.

## 문제 해결

| 증상 | 확인 사항 |
| --- | --- |
| Connect가 비활성화됨 | 시작 시 설정 파일 읽기·생성 오류 또는 데이터 폴더 쓰기 오류 확인. 최초 연결 시도 중에도 잠시 비활성화됩니다. |
| 명령 연결 실패 | 카메라 전원, IP, CMD Port, 방화벽 및 프로필의 `transMeth` 확인 |
| Serial 연결 실패 | COM 포트 이름, 포트 점유 여부, 57600 / 8N1 / 흐름 제어 없음 설정 확인 |
| 명령은 연결되지만 영상이 안 나옴 | RTSP URL·포트·경로·ID/PW 및 `RTSP error` 확인. 영상과 명령은 별도 연결입니다. |
| 영상은 보이지만 제어할 수 없음 | `CMD connected.` 여부 및 명령 연결 확인 |
| POS./SPD. 입력이 적용되지 않음 | Enter 입력 여부, 정수 형식, 속도 0~4, 장비 위치 한계 및 명령 연결 확인 |
| 설정 표시가 실제 장비와 다름 | 영상 설정 `Refresh`를 누르고 응답 확인. Camera Data의 Refresh는 다른 정보를 조회합니다. |
| 재부팅 후 재연결 실패 | 장비 부팅을 기다린 뒤 수동 Connect. 초기화로 IP 등 설정이 변경되었는지 확인 |
| Failed to read setting / 복호화 오류 | JSON 형식과 실행 중인 Windows 사용자 확인. 프로필 복구 절차는 위 데이터 경로 설명 참고 |
| 실행 시 Qt/FFmpeg DLL 오류 | 빌드 후 배포 결과 확인. 실행 파일과 DLL·Qt 플러그인 폴더를 함께 배치했는지 확인 |

## 개발 참고

| 파일 | 역할 |
| --- | --- |
| `mainwindow.cpp` | 연결 생명주기, 모델 로드, 수신 명령 분배, 재연결 |
| `mainwindow.ui`, `mainwindow_ui.cpp` | 화면 구성과 위젯 생성 |
| `camfunctioncontrol.cpp` | 렌즈·영상 제어 및 버튼 이벤트 |
| `cameraInfo.cpp` | 카메라·렌즈·영상 설정 응답 표시, 저장·재부팅 요청 |
| `commandService.*` | TCP / Serial 연결 및 패킷 송수신 |
| `tsmProtocol.*` | 22바이트 TSM 패킷 인코딩·디코딩, 체크섬 및 명령 생성 |
| `streamService.*`, `ffmpegDecoder.*`, `videoWidget.*` | RTSP 수신, 디코딩 및 영상 표시 |
| `config.*`, `appPath.*` | 프로필 파일, 계정 암호화 및 데이터 경로 |
| `assets/` | 아이콘·스타일 리소스 |
| `tests/` | 프로토콜·로컬 TCP 및 렌즈 UI 테스트 소스 |
| `Doc/` | TSM-R1M ICD PDF 문서 |

프로토콜 헤더의 기준 문서는 TSM-R1M ICD v0.5입니다. `Doc/`에는 v0.5와 v0.6 문서가 있으므로 장비 펌웨어와 규격 버전의 일치 여부를 확인하세요.

프로토콜 테스트는 기본적으로 비활성화되어 있습니다. 빌드 환경을 준비한 뒤 다음과 같이 실행할 수 있습니다.

```powershell
cmake -S . -B build/manual -DTESTTOOL_BUILD_PROTOCOL_TESTS=ON
cmake --build build/manual --target tsm_protocol_tests
ctest --test-dir build/manual -C Release -R tsm_protocol_tests --output-on-failure
```

Windows 렌즈 UI 테스트용 `TESTTOOL_BUILD_UI_TESTS` 옵션도 있지만, 현재 CMake의 해당 테스트 타깃에는 `camfunctioncontrol.cpp`와 `customdesign.cpp`가 포함되어 있지 않습니다. 현 소스 구성에 맞게 타깃을 보완한 뒤 사용해야 합니다. 이 README 작성 과정에서는 빌드 및 실제 카메라 동작 테스트를 실행하지 않았습니다.
