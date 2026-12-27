obj-m += netlink.o

KDIR := /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)

MOK_KEY ?= ../task1/MOK.priv
MOK_CERT ?= ../task1/MOK.der

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

sign: all
	$(KDIR)/scripts/sign-file sha256 $(MOK_KEY) $(MOK_CERT) netlink.ko

user: user.c
	gcc -Wall -O2 -o netlink_user user.c

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
	rm -f netlink_user
