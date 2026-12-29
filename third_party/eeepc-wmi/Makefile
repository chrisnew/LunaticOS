ifeq ($(KERNELRELEASE),)

KERNELDIR ?= /lib/modules/$(shell uname -r)/build
.PHONY: build clean
build clean:
	$(MAKE) -C $(KERNELDIR) M=$(CURDIR) $(if $(filter clean,$@),clean,modules)

else

obj-m := eeepc-wmi.o

endif
