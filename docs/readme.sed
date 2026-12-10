# Adapts README.md to the generated documentation (FILTER_PATTERNS in the
# Doxyfile), where pictures and plain files are all in one folder.
s,src="(docs/screenshots|packaging/icons)/,src=",g
s,\[([^]]*)\]\((LICENSE|THIRD-PARTY-LICENSES\.txt|Doxyfile)\),<a href="\2">\1</a>,g
