# 환세취호전 한국어판 · Hwanse2 Compat

Windows 10·11에서 옛날 PC판 환세취호전의 화면이 뜨지 않을 때 시도할 수 있는 비공식 호환 DLL입니다. 게임의 DirectDraw 화면 출력을 GDI로 바꾸고 창 모드 전환을 지원합니다. **게임과 데이터 파일은 직접 준비해 주세요.**

## 내 버전도 쓸 수 있나요?

| 실행 파일 | v0.2.0부터 지원하는 기능 |
| --- | --- |
| 아래 SHA-256과 일치하는 한국어판 | 화면 호환과 글꼴 폭 보정. 기술 메뉴는 해당 버전의 메뉴 구조까지 확인한 뒤 보정합니다. |
| 해시가 다른 Hwanse2.exe | 같은 폴더에 GAMEDATA.DAT가 있으면 화면 호환만 시도합니다. 게임 내부의 글꼴과 메뉴에는 접근하지 않습니다. |

두 번째 모드는 기존과 같은 32비트 DirectDraw 1 호출과 640×480, 256색 화면을 사용하는 판본을 위한 실험 기능입니다. 다른 실행 파일의 호환 여부나 배포처의 신뢰성을 보증하지 않습니다. 출처가 불분명하면 실행 전에 출처를 확인하고 보안 검사를 하세요. [실행 파일 비교 및 설치 안내](https://hwanse.dev/windows/)

## 다운로드

Windows **설정 → 시스템 → 정보 → 시스템 종류**에서 프로세서를 확인하고 ZIP 하나를 받으세요.

| 내 PC | 다운로드 |
| --- | --- |
| x64 기반 프로세서 (Intel·AMD) | [Windows x64용 ZIP](https://github.com/hwanse-dev/hwanse2-compat/releases/latest/download/hwanse2-compat-windows-x64.zip) |
| ARM 기반 프로세서 (예를 들어 Snapdragon) | [Windows Arm64용 ZIP](https://github.com/hwanse-dev/hwanse2-compat/releases/latest/download/hwanse2-compat-windows-arm64.zip) |

두 ZIP에는 같은 32비트 `ddraw.dll`과 PC 종류에 맞는 한국어 설명서가 들어 있습니다. [32비트 게임은 32비트 DLL을 사용합니다](https://learn.microsoft.com/ko-kr/windows/win32/winprog64/running-32-bit-applications). [릴리스와 ZIP 체크섬](https://github.com/hwanse-dev/hwanse2-compat/releases/latest)도 확인할 수 있습니다.

## 실행 방법

1. 게임을 종료하고 **게임 폴더 전체와 세이브를 백업**합니다. 다른 호환 패치가 없는 복사본에서 진행하세요.
2. 다운로드한 ZIP을 풀고 `ddraw.dll` 하나만 복사본의 **Hwanse2.exe 바로 옆**에 넣습니다. 같은 이름의 DLL이 이미 있다면 덮어쓰지 마세요. Windows 시스템 폴더에도 넣지 마세요.
3. 복사본의 **Hwanse2.exe를 더블클릭**하세요. DLL을 직접 실행하거나 등록할 필요가 없습니다.
4. **Alt + Enter**로 창 모드와 전체 화면을 전환해 보세요.

~~~text
환세취호전/
├─ Hwanse2.exe     ← 실행할 파일
├─ ddraw.dll       ← 새로 넣은 파일
└─ 기존 게임 데이터와 세이브
~~~

**원상 복구**하려면 게임 종료 후 직접 추가한 `ddraw.dll`만 폴더 밖으로 옮기세요. 플레이 중 변경한 세이브는 그대로 남습니다.

## 실행되지 않는다면

게임 데이터가 모두 있는지, 압축을 푼 DLL이 실행 파일과 같은 폴더에 있는지 확인하세요. 게임 폴더에서 PowerShell을 열고 다음 명령을 실행하면 어떤 모드가 적용될지 확인할 수 있습니다.

~~~powershell
Get-FileHash .\Hwanse2.exe -Algorithm SHA256
~~~

- 테스트한 Hwanse2.exe의 크기는 1,523,200바이트이며 SHA-256은 아래와 같습니다.

~~~text
E6462FBD0F0BCDB7BA1984B3C81577F3241E543495CA5FACE5104F5276EAF1D8
~~~

- 이 해시는 실험에 사용한 파일의 식별값입니다. 다른 해시만으로 변조나 감염을 판정할 수 없습니다.
- 기존 기준판 테스트 환경은 Windows 11 ARM64 빌드 26300, 한국어 코드 페이지 949입니다. 타이틀, 1장 세이브 불러오기, 기본기 선택, 도구 수량, 포커스 복귀와 Alt+Enter를 확인했습니다. 새 화면 전용 모드는 별도 테스트 프로그램으로 검증했습니다. 다른 유통판, Windows 10과 Windows 11 x64에서 실제 게임 플레이, 다중 모니터, 전 장 플레이는 검증 전입니다.
- 묘화 스킵과 MIDI 음색은 수정하지 않습니다. 묘화 스킵은 꺼 둔 상태로 테스트했습니다. 기술 메뉴 강제 종료 자체는 이번 장치에서 재현되지 않았습니다.

## 설계

게임이 사용하는 DirectDraw 1 메서드를 구현했습니다. 지원하지 않는 메서드는 오류를 반환합니다. 640×480 인덱스 화면과 팔레트를 시스템 메모리에서 유지하고 Windows GDI로 4:3 중앙 정렬해 표시합니다. 원본 해상도보다 큰 클라이언트 영역에서는 정수 배율을 씁니다. 화면 모드 변경과 독점 권한은 요청하지 않습니다.

확인된 빌드의 실행 중 글꼴 설정과 게임 메뉴 이벤트 표를 사용합니다. 캠프 기술 선택 시 파티 순번에서 인물별 기술 목록을 찾고, 현재 MP와 비용을 비교해 빈칸·사용 가능·MP 부족을 구별합니다. 그 밖의 메뉴는 기존 처리를 유지합니다. 게임의 실행 코드와 디스크 파일은 수정하지 않습니다.

## 빌드

Windows SDK와 Visual Studio C++ x86 빌드 도구가 필요합니다. 프로젝트 루트에서 build.cmd test를 실행하세요. 성공 시 build/ddraw.dll이 생성됩니다. 단위 테스트에는 원작 파일이 필요하지 않습니다. 빌드가 성공하면 Python 3.9 이상에서 `python package.py`로 두 ZIP과 SHA-256 목록을 `build/release/`에 생성합니다. GitHub Actions에서도 Windows x64에서 빌드와 DLL 로딩, 단위 테스트, 패키지 검사를 수행합니다.

## 릴리스

기본 브랜치와 수동 실행에서는 테스트한 ZIP 두 개와 SHA-256 목록을 빌드 결과물로 보관합니다. 테스트를 통과한 커밋에 새 `v숫자.숫자.숫자` 태그를 만들어 푸시하면 태그 빌드가 다시 테스트를 수행합니다. 별도 게시 작업이 같은 실행의 결과물과 체크섬을 대조한 뒤 GitHub Releases에 올립니다. 기존 태그나 릴리스는 덮어쓰지 않습니다.

## 참고

- [한국어판 호환성 선행 분석 4.5, 4.6](https://github.com/flvrdoyster/suiko-web-v2/blob/main/NOTES.md)
- [DirectDraw 인터페이스](https://learn.microsoft.com/en-us/windows/win32/api/ddraw/nn-ddraw-idirectdraw)

비공식 팬 프로젝트입니다. 오류를 보고할 때에는 OS 빌드, CPU 종류, 게임 EXE의 SHA-256과 재현 순서만 공유해 주세요.
