@echo off
cd /d "%~dp0"
rem DNF_Engine post-build. %1 = Debug or Release
rem dll -> Client\Bin\%1, Tool\Bin\%1 / lib -> EngineSDK\Lib\%1 / headers -> EngineSDK\Inc
if "%1"=="" (echo UpdateLib.bat: configuration argument missing & exit /b 1)
for %%P in (DNF_Client DNF_Tool) do (
    xcopy /y /q /i .\DNF_Engine\Bin\%1\DNF_Engine.dll .\%%P\Bin\%1\
    rem third-party runtime dlls sit in Bin\, the exe needs them next to it
    for %%D in (fmod.dll fmodL.dll D3DCompiler_47.dll) do xcopy /y /q .\%%P\Bin\%%D .\%%P\Bin\%1\
)
xcopy /y /q /i .\DNF_Engine\Bin\%1\DNF_Engine.lib .\EngineSDK\Lib\%1\
xcopy /y /q /s .\DNF_Engine\Public\*.* .\EngineSDK\Inc\
exit /b 0
