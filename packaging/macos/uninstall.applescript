-- "Uninstall OpenRig": removes what the installer put on this Mac.
-- Built into an app by make-pkg.sh and installed in Applications.
set theTitle to "Uninstall OpenRig"
set theQuestion to "Remove OpenRig from this Mac?" & return & return & ¬
	"This removes the OpenRig app and the VST3, AU and CLAP plug-ins." & return & return & ¬
	"Your presets, captures, impulse responses and recordings in Documents/OpenRig are kept."
try
	display dialog theQuestion buttons {"Cancel", "Remove"} default button "Cancel" cancel button "Cancel" with icon caution with title theTitle
on error number -128
	return
end try

-- Copies in the user's own plug-in folders need no password.
do shell script "rm -rf \"$HOME/Library/Audio/Plug-Ins/VST3/OpenRig.vst3\" \"$HOME/Library/Audio/Plug-Ins/Components/OpenRig.component\" \"$HOME/Library/Audio/Plug-Ins/CLAP/OpenRig.clap\"; true"

set theRemoval to "rm -rf '/Applications/OpenRig.app' '/Library/Audio/Plug-Ins/VST3/OpenRig.vst3' '/Library/Audio/Plug-Ins/Components/OpenRig.component' '/Library/Audio/Plug-Ins/CLAP/OpenRig.clap'; " & ¬
	"for p in org.openrig.vst3 org.openrig.au org.openrig.clap org.openrig.app org.openrig.uninstaller; do pkgutil --forget $p >/dev/null 2>&1; done; " & ¬
	"rm -rf '/Applications/Uninstall OpenRig.app'; true"
try
	do shell script theRemoval with administrator privileges
on error number -128
	return -- the password prompt was cancelled: nothing was removed
end try

display dialog "OpenRig has been removed." & return & return & "If a DAW is open, restart it so it forgets the plug-in." buttons {"OK"} default button "OK" with title theTitle
