obj-m += chardev.o

KDIR := /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)

MOK_KEY ?= ../task1/MOK.priv
MOK_CERT ?= ../task1/MOK.der

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

sign: all
	$(KDIR)/scripts/sign-file sha256 $(MOK_KEY) $(MOK_CERT) chardev.ko

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
