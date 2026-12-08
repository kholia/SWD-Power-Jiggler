JLINK ?= JLinkExe
JLINK_SPEED ?= 1000
JLINK_COMMAND_FILE ?=

BAT32_PACK := Cmsemicon.BAT32G133B.0.3.0.pack
JLINK_DIR := .jlink
JLINK_SETTINGS := $(JLINK_DIR)/JLinkSettings.ini
JLINK_LOADERS := $(addprefix $(JLINK_DIR)/Flash/,BAT32G133GC.FLM BAT32G133_DataFlash.FLM)

.PHONY: list dump jlink-pack jlink dump-flash

dump:
	JLinkExe -device CORTEX-M0 -if SWD -speed 4000 -autoconnect 1 -CommandFile dump_cmds_before.txt
	bash -c "sleep 16"
	JLinkExe -device CORTEX-M0 -if SWD -speed 4000 -autoconnect 1 -CommandFile dump_cmds_after.txt

jlink-pack: $(JLINK_DIR)/JLinkDevices.xml $(JLINK_SETTINGS) $(JLINK_LOADERS)

$(JLINK_DIR)/JLinkDevices.xml: jlink/JLinkDevices.xml
	mkdir -p "$(@D)"
	cp "$<" "$@"

$(JLINK_SETTINGS):
	mkdir -p "$(@D)"
	touch "$@"

$(JLINK_DIR)/Flash/%.FLM: $(BAT32_PACK)
	mkdir -p "$(@D)"
	@set -e; tmp=$$(mktemp "$@.XXXXXX"); \
	trap 'rm -f "$$tmp"' EXIT; \
	unzip -p "$<" "Flash/$(@F)" > "$$tmp"; \
	mv "$$tmp" "$@"

# Commander discovers JLinkDevices.xml beside its settings file.
# Run interactively with make jlink, or pass JLINK_COMMAND_FILE=commands.jlink.
jlink dump-flash: jlink-pack
	"$(JLINK)" -SettingsFile "$(abspath $(JLINK_SETTINGS))" \
		-Device BAT32G133B -If SWD -Speed "$(JLINK_SPEED)" -AutoConnect 1$(if $(JLINK_CONNECT_SCRIPT), \
		-JLinkScriptFile "$(JLINK_CONNECT_SCRIPT)")$(if $(JLINK_COMMAND_FILE), \
		-ExitOnError 1 -CommandFile "$(JLINK_COMMAND_FILE)")

dump-flash: private override JLINK_COMMAND_FILE := jlink/dump-flash.jlink
dump-flash: private JLINK_CONNECT_SCRIPT := $(abspath jlink/connect-under-reset.JLinkScript)
dump-flash: jlink/dump-flash.jlink jlink/connect-under-reset.JLinkScript | flash-dump

flash-dump:
	mkdir -p "$@"
