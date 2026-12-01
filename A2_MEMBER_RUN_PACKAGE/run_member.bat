@echo off
setlocal
cd /d "%~dp0"

echo ============================================
echo  A2 MEMBER A* - TU DONG CHAY THI NGHIEM
echo ============================================
echo.

where py >nul 2>nul
if %errorlevel%==0 (
    set "PYTHON=py"
) else (
    set "PYTHON=python"
)

%PYTHON% --version
if errorlevel 1 (
    echo [LOI] Khong tim thay Python. Cai Python 3.10 tro len va chon Add Python to PATH.
    pause
    exit /b 1
)

echo.
echo Dang cai/cap nhat thu vien: networkx matplotlib...
%PYTHON% -m pip install -q -r requirements.txt
if errorlevel 1 (
    echo [LOI] Khong the cai thu vien.
    pause
    exit /b 1
)

echo.
echo Dang chay test va cac lan benchmark...
%PYTHON% run_all.py
set ERR=%errorlevel%

echo.
if %ERR%==0 (
    echo [HOAN THANH] Ket qua nam trong thu muc:
    echo    %~dp0output
) else (
    echo [LOI] Co loi xay ra. Hay doc phan thong bao o tren.
)
echo.
pause
exit /b %ERR%
