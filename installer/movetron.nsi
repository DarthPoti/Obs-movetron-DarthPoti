; Movetron by DarthPoti - instalador para Windows (NSIS) con la plantilla común CodePoti
; Copyright (C) 2026 DarthPoti
; SPDX-License-Identifier: GPL-3.0-or-later
;
; makensis -DVERSION=x.y.z -DPKG=<carpeta del paquete> -DOUTFILE=<exe> movetron.nsi
; Instala en la carpeta nueva de OBS (C:\ProgramData\obs-studio\plugins\movetron), válida en OBS 34;
; con OBS 30-32 deja además la copia que esas versiones buscan. Ver codepoti-instalador.nsh.

!define CP_ID     "movetron"
!define CP_NOMBRE "Movetron"
!define CP_FRASE  "el plugin de OBS que mueve, escala y desenfoca fuentes con animación"

!include "${__FILEDIR__}\codepoti-instalador.nsh"
