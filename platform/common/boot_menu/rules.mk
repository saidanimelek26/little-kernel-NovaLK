LOCAL_DIR := $(GET_LOCAL_DIR)

INCLUDES += \
	-I$(LK_TOP_DIR)/include \
	-I$(LK_TOP_DIR)/platform/$(PLATFORM)/include \
	-I$(LK_TOP_DIR)/platform/common/include

OBJS += \
	$(LOCAL_DIR)/nova_gfx.o \
	$(LOCAL_DIR)/nova_input.o \
	$(LOCAL_DIR)/boot_menu.o \
	$(LOCAL_DIR)/fastboot_ui.o \
	$(LOCAL_DIR)/snake.o \
	$(LOCAL_DIR)/pacman.o \
	$(LOCAL_DIR)/lock_store.o \
	$(LOCAL_DIR)/lock_ui.o \
	$(LOCAL_DIR)/nova_apps_sys.o \
	$(LOCAL_DIR)/nova_apps_util.o \
	$(LOCAL_DIR)/novaos.o

ifeq ($(PLATFORM),mt6765)
OBJS += \
	$(LOCAL_DIR)/consys.o \
	$(LOCAL_DIR)/consys_fw.o
else
OBJS += \
	$(LOCAL_DIR)/consys_stub.o
endif

ifeq ($(strip $(SAMSUNG_ODIN_SUPPORT)),yes)
OBJS += $(LOCAL_DIR)/odin_ui.o
endif
