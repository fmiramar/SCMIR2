+ String {
	// Cross-platform shell path quoting (double-quoted on Windows, single-quoted on POSIX)
	asUnixPath {
		if(thisProcess.platform.name == \windows) {
			^this.quote
		} {
			^"'" ++ this.replace("'", "'\\''") ++ "'"
		};
	}
}
