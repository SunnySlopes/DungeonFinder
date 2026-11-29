@echo off
setlocal
cd /d "%~dp0"
if "%JAVA_HOME%"=="" (
  echo JAVA_HOME is not set
  exit /b 1
)
powershell -ExecutionPolicy Bypass -File "%~dp0build.ps1" -Jni
if errorlevel 1 exit /b 1
if not exist "build\java" mkdir build\java
"%JAVA_HOME%\bin\javac.exe" -encoding UTF-8 -d build\java ^
  java\com\sunnyslopes\dungeonfinder\Dungeon.java ^
  java\com\sunnyslopes\dungeonfinder\Cluster.java ^
  java\com\sunnyslopes\dungeonfinder\DungeonBridge.java
echo JNI library: build\dungeonjni.dll
echo Classes: build\java\com\sunnyslopes\dungeonfinder
endlocal
