@echo off
cd /d "%~dp0"
rem DNF_Engine post-build: dll -> Client\Bin, lib + headers -> EngineSDK
xcopy /y /q .\DNF_Engine\Bin\DNF_Engine.dll .\DNF_Client\Bin\
xcopy /y /q .\DNF_Engine\Bin\DNF_Engine.dll .\DNF_Tool\Bin\
xcopy /y /q .\DNF_Engine\Bin\DNF_Engine.lib .\EngineSDK\Lib\
xcopy /y /q /s .\DNF_Engine\Public\*.* .\EngineSDK\Inc\
exit /b 0
