SUBDIRS = src
sysconf_DATA = swapspace.conf
dist_man8_MANS = doc/swapspace.8
EXTRA_DIST = swapspace.conf swapspace.lsbinit swapspace.service doc

install-data-local:
	$(MKDIR_P) -m 700 $(DESTDIR)/$(localstatedir)/lib/swapspace
	$(MKDIR_P) $(DESTDIR)$(prefix)/lib/systemd/system
	$(INSTALL_DATA) $(srcdir)/swapspace.service $(DESTDIR)$(prefix)/lib/systemd/system/
