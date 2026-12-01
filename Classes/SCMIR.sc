// Central class for music information retrieval operations in SuperCollider (SCMIR2)
// Original SCMIR by Nick Collins (GNU GPL v3.0); cross-platform architecture updated for SCMIR2.

SCMIR {

	classvar <soundfile;
	classvar <tempdir;
	classvar <samplingrate;
	classvar <framehop, <hoptime, <framerate;
	classvar <executabledirectory;
	classvar customExecutableDir;
	classvar cachedPlatformSubdir;
	classvar attemptedAutoBuild = false;
	classvar <globalfeaturenorms;
	classvar <>lamelocation;
	classvar <>nrtoutputfilename;
	classvar <>nrtanalysisfilename;
	classvar >numcpus;
	classvar <>nrtanalysisuniquenum;
	classvar <>nrtanalysisuniquenumMax;
	classvar <>nummp3tempfiles;
	classvar <>mp3tempindex;

	*initClass {
		var baseDir, defaultTmp;

		Class.initClassTree(Platform);

		soundfile = SoundFile.new;

		samplingrate = 44100;
		framehop = 1024;
		framerate = samplingrate / framehop;
		hoptime = framerate.reciprocal;

		baseDir = PathName(SCMIR.filenameSymbol.asString).pathOnly +/+ "..";
		customExecutableDir = nil;
		cachedPlatformSubdir = nil;
		attemptedAutoBuild = false;
		executabledirectory = baseDir +/+ "scmirexec" +/+ "";

		mp3tempindex = 0;
		numcpus = nil; // detected lazily on first parallel call to keep SC startup instant
		nummp3tempfiles = 13;

		defaultTmp = Platform.defaultTempDir;
		if(defaultTmp.isNil or: { defaultTmp.isEmpty }) {
			defaultTmp = if(thisProcess.platform.name == \windows, {
				("TEMP".getenv ? "TMP".getenv ? ".") +/+ ""
			}, {
				"/tmp/"
			});
		};
		SCMIR.setTempDir(defaultTmp);

		SCMIR.initGlobalFeatureNorms;

		lamelocation = nil; // resolved lazily across platforms when needed

		if(thisProcess.platform.name == \windows) {
			nrtoutputfilename = tempdir +/+ "SCMIR_NRToutput.wav";
		} {
			nrtoutputfilename = "/dev/null";
		};
		nrtanalysisfilename = tempdir +/+ "NRTanalysis";

		nrtanalysisuniquenum = 0;
		nrtanalysisuniquenumMax = 256;
	}

	*repoRoot {
		^(PathName(SCMIR.filenameSymbol.asString).pathOnly +/+ "..")
	}

	// Cross-platform Desktop/SCMIR folder for saving analysis files & examples (creates folder if absent)
	*desktopDir { |subdir|
		var base = Platform.userHomeDir +/+ "Desktop" +/+ "SCMIR";
		var target = if(subdir.notNil, { base +/+ subdir.asString }, { base });
		if(File.exists(target).not) {
			File.mkdir(target);
		};
		^target
	}

	// Path to bundled CC0 example audio files
	*exampleAudioDir {
		^(SCMIR.repoRoot +/+ "examples" +/+ "audio")
	}

	*numcpus {
		if(numcpus.isNil) {
			numcpus = Platform.case(
				\osx, {
					var out = ["sysctl", "-n", "hw.ncpu"].unixCmdGetStdOut;
					out.asInteger
				},
				\linux, {
					var out = ["nproc"].unixCmdGetStdOut;
					out.asInteger
				},
				\windows, {
					("NUMBER_OF_PROCESSORS".getenv ? "4").asInteger
				},
				{ 4 }
			);
			if(numcpus.isNil or: { numcpus < 1 }) {
				numcpus = 4;
			};
			nummp3tempfiles = (3 * numcpus) + 1;
		};
		^numcpus
	}

	*platformExecSubdir {
		if(cachedPlatformSubdir.isNil) {
			cachedPlatformSubdir = Platform.case(
				\osx, { "macos" },
				\windows, {
					var arch = ("PROCESSOR_ARCHITECTURE".getenv ? "AMD64").asString.toUpper;
					if(arch.contains("ARM"), { "windows-arm64" }, { "windows-x64" })
				},
				\linux, {
					var mach = (["uname", "-m"].unixCmdGetStdOut ? "x86_64").replace("\n", "").replace("\r", "").stripWhiteSpace;
					case
					{ (mach == "aarch64") or: { mach == "arm64" } } { "linux-aarch64" }
					{ mach.beginsWith("armv7") or: { mach == "armhf" } } { "linux-armv7l" }
					{ true } { "linux-x86_64" }
				},
				{ "unix" }
			);
			executabledirectory = SCMIR.repoRoot +/+ "scmirexec" +/+ cachedPlatformSubdir +/+ "";
		};
		^cachedPlatformSubdir
	}

	*executablePath { |name|
		var ext = if(thisProcess.platform.name == \windows, { ".exe" }, { "" });
		var binName = name.asString ++ ext;
		var execRoot = SCMIR.repoRoot +/+ "scmirexec";
		var subdir = SCMIR.platformExecSubdir;
		var candidates = List[];
		var found;

		if(customExecutableDir.notNil) {
			candidates.add(customExecutableDir +/+ binName);
		};
		candidates.add(execRoot +/+ subdir +/+ binName);
		if(subdir == "windows-arm64") {
			candidates.add(execRoot +/+ "windows-x64" +/+ binName);
		};
		candidates.add(execRoot +/+ binName);

		found = candidates.detect { |p| File.exists(p) };
		if(found.notNil) { ^found };

		if(attemptedAutoBuild.not) {
			attemptedAutoBuild = true;
			"SCMIR: Precompiled '%' not found for %; attempting local CMake build...".format(binName, subdir).postln;
			if(SCMIR.buildExecutables) {
				found = candidates.detect { |p| File.exists(p) };
				if(found.notNil) { ^found };
			};
		};

		Error(
			"SCMIR executable '%' not found (searched %). Run SCMIR.buildExecutables (requires CMake + C++17 compiler) or install a prebuilt SCMIR2 release.".format(
				binName, candidates.asArray
			)
		).throw;
	}

	*buildExecutables { |cmakePath|
		var cmakeExe = cmakePath ?? { SCMIR.findProgram("cmake", ["/opt/homebrew/bin/cmake", "/usr/local/bin/cmake", "/usr/bin/cmake"]) };
		var srcDir = SCMIR.repoRoot +/+ "Source";
		var buildDir = SCMIR.getTempDir +/+ "scmir2_cmake_build";
		var code1, code2, code3, macDir;

		if(cmakeExe.isNil) {
			"SCMIR.buildExecutables: 'cmake' not found on PATH.".warn;
			^false
		};
		if(File.exists(srcDir +/+ "CMakeLists.txt").not) {
			"SCMIR.buildExecutables: Source/CMakeLists.txt not found at %.".format(srcDir).warn;
			^false
		};

		File.mkdir(buildDir);
		code1 = SCMIR.external([cmakeExe, "-S", srcDir, "-B", buildDir, "-DCMAKE_BUILD_TYPE=Release"]);
		if(code1 != 0) { ^false };
		code2 = SCMIR.external([cmakeExe, "--build", buildDir, "--config", "Release"]);
		if(code2 != 0) { ^false };
		code3 = SCMIR.external([cmakeExe, "--install", buildDir, "--config", "Release"]);
		if(File.exists(buildDir)) {
			File.deleteAll(buildDir);
		};
		if(code3 == 0 and: { thisProcess.platform.name == \osx }) {
			macDir = SCMIR.repoRoot +/+ "scmirexec" +/+ "macos";
			["noveltycurve", "similaritymatrix", "gmm", "hmm", "NeuralNet"].do { |bin|
				var p = macDir +/+ bin;
				if(File.exists(p)) {
					SCMIR.external(["codesign", "-s", "-", "--force", p]);
				};
			};
		};
		^(code3 == 0)
	}

	*findProgram { |progName, extraPaths = #[]|
		var isWin = (thisProcess.platform.name == \windows);
		var sep = if(isWin, { $; }, { $: });
		var binNames = if(isWin and: { progName.endsWith(".exe").not }, { [progName ++ ".exe", progName] }, { [progName] });
		var pathDirs = ("PATH".getenv ? "").split(sep).reject(_.isEmpty);

		extraPaths.do { |p|
			if(File.exists(p)) { ^p };
		};
		pathDirs.do { |dir|
			binNames.do { |b|
				var candidate = dir +/+ b;
				if(File.exists(candidate)) { ^candidate };
			};
		};
		^nil
	}

	*findLame {
		if(lamelocation.notNil and: { File.exists(lamelocation) }) {
			^lamelocation
		};
		lamelocation = SCMIR.findProgram("lame", [
			"/opt/homebrew/bin/lame",
			"/usr/local/bin/lame",
			"/usr/bin/lame"
		]);
		^lamelocation
	}

	*checkUGens {
		if(\FeatureSave.asClass.isNil) {
			Error("SCMIR requires SCMIRUGens (FeatureSave, Chromagram, SensoryDissonance, etc.) from sc3-plugins. Please install sc3-plugins for your platform.").throw;
		};
	}

	*safeDelete { |path|
		if(path.notNil and: { path != "/dev/null" } and: { path != "NUL" } and: { File.exists(path) }) {
			File.delete(path);
		};
	}

	*setFrameHop { |hopsize|
		if((hopsize != 1024) && (hopsize != 512)) {
			"SCMIR:setFrameHop: only hopsize of 1024 or 512 supported".postln;
			^nil
		};
		framehop = hopsize;
		framerate = samplingrate / framehop;
		hoptime = framerate.reciprocal;
	}

	*frameTime { |whichframe|
		^((framehop * whichframe) + 2048) / samplingrate
	}

	*setTempDir { |tmpdirectory|
		tempdir = tmpdirectory;
		if(tempdir.notNil) {
			if((tempdir.last != $/) && (tempdir.last != $\\)) {
				tempdir = tempdir ++ Platform.pathSeparator;
			};
			if(File.exists(tempdir).not) {
				File.mkdir(tempdir);
			};
			nrtanalysisfilename = tempdir +/+ "NRTanalysis";
			if(thisProcess.platform.name == \windows) {
				nrtoutputfilename = tempdir +/+ "SCMIR_NRToutput.wav";
			};
		};
	}

	*getTempDir {
		^(tempdir ? "")
	}

	*setExecutableDir { |execdir|
		customExecutableDir = execdir;
		executabledirectory = execdir;
		if(executabledirectory.notNil) {
			if((executabledirectory.last != $/) && (executabledirectory.last != $\\)) {
				executabledirectory = executabledirectory ++ Platform.pathSeparator;
			};
		};
	}

	*clearResources {
		var temp;
		Pipe.closeAll;
		UnixFILE.closeAll;
		temp = 0 ! 100;
		temp = nil;
		temp = 0 ! 100;
		if(thisThread.class == Routine) {
			0.05.wait;
		};
	}

	*waitStatus {
		^(thisThread.class == Routine)
	}

	*waitIfRoutine { |time|
		if(thisThread.class == Routine) {
			time.wait;
		};
	}

	// Supports both argv Arrays (shell-free, cross-platform) and legacy command Strings.
	// Note: SuperCollider's unixCmd requires postOutput=true so its reader thread waits on process exit before firing action.
	*external { |command, scorerender = false, limit = 2000, postOutput = true|
		var exitCode = 0;
		var argv, pipe, line, cmdStr;

		if(thisThread.class == Routine) {
			exitCode = SCMIR.waitOnUnixCmd(command, limit, true);
		} {
			if(command.isKindOf(SequenceableCollection) and: { command.isString.not }) {
				argv = command.collect(_.asString);
				pipe = Pipe.argv(argv, "r");
				line = pipe.getLine;
				while({ line.notNil }, {
					if(postOutput) { line.postln };
					line = pipe.getLine;
				});
				exitCode = pipe.close;
			} {
				cmdStr = command.asString;
				if(scorerender or: { thisProcess.platform.name == \windows }) {
					if((thisProcess.platform.name == \windows) and: { cmdStr.beginsWith("\"") }) {
						cmdStr = "\"" ++ cmdStr ++ "\"";
					};
					exitCode = cmdStr.systemCmd;
				} {
					exitCode = SCMIR.pipe(cmdStr, postOutput);
				};
			};
		};
		^exitCode
	}

	*processWait { |processname, limit = 2000|
		// Retained for backwards compatibility; prefer SCMIR.external / waitOnUnixCmd
		SCMIR.waitIfRoutine(0.05);
	}

	*pipe { |command, postOutput = true|
		var pipe, line, code;
		pipe = Pipe(command, "r");
		line = pipe.getLine;
		while({ line.notNil }, {
			if(postOutput) { line.postln };
			line = pipe.getLine;
		});
		code = pipe.close;
		^code
	}

	// Event-driven wait on child process completion via unixCmd action + Condition (works on macOS, Linux & Windows)
	// IMPORTANT: postOutput must be true in SuperCollider so _String_POpen/_Array_POpen waits for process termination!
	*waitOnUnixCmd { |command, limit = 2000, postOutput = true|
		var cond = Condition(false);
		var exitCode = nil;
		var cmdToRun = if(command.isKindOf(SequenceableCollection) and: { command.isString.not }, {
			command.collect(_.asString)
		}, {
			command.asString
		});

		cmdToRun.unixCmd({ |res, pid|
			exitCode = res;
			cond.test = true;
			cond.signal;
		}, true);

		cond.wait;
		^exitCode
	}

	// Self-contained percentile helper (eliminates external MathLib Quark dependency)
	*prPercentile { |array, percentiles = #[0.25, 0.5, 0.75], sort = true|
		var sorted, maxIdx;
		if(array.isEmpty) { ^percentiles.collect { 0.0 } };
		sorted = if(sort, { array.copy.sort }, { array });
		maxIdx = sorted.size - 1;
		^percentiles.collect { |p|
			var pos = (p.clip(0.0, 1.0)) * maxIdx;
			var lo = pos.floor.asInteger;
			var hi = pos.ceil.asInteger;
			var frac = pos - lo;
			if(lo == hi, { sorted[lo] }, { (sorted[lo] * (1.0 - frac)) + (sorted[hi] * frac) })
		}
	}

	*peakPick { |curve, reach = 15, exaggeration = 5, threshold = 1.0, minseparation = 20|
		var peakcurve;
		var maxindex = curve.size - 1;
		var list;
		var sep = 0;

		peakcurve = Array.fill(curve.size, { |i|
			var below, above;
			var sum = 0.0;
			var now = curve[i];

			below = (i - reach).max(0);
			above = (i + reach).min(maxindex);

			for(below, above, { |j|
				var temp = now - curve[j];
				if(temp < 0.0) { temp = exaggeration * temp };
				sum = sum + temp;
			});
			sum
		});

		list = List[];
		peakcurve.do { |val, i|
			if(sep > 0) { sep = sep - 1 };
			if((val > threshold) and: (sep == 0)) {
				list.add(i);
				sep = minseparation;
			};
		};

		^[list, peakcurve]
	}

	*initGlobalFeatureNorms {
		globalfeaturenorms = nil;
	}

	*setGlobalFeatureNorms { |norms|
		globalfeaturenorms = norms;
	}

	*lookupGlobalFeatureNorms { |which|
		^[globalfeaturenorms[0][which], globalfeaturenorms[1][which]]
	}

	*saveGlobalFeatureNorms { |filename|
		var archive;
		filename = filename ?? { SCMIR.getTempDir +/+ "globalfeaturenorms.scmirZ" };
		archive = SCMIRZArchive.write(filename);
		archive.writeItem(globalfeaturenorms);
		archive.writeClose;
	}

	*loadGlobalFeatureNorms { |filename|
		var archive;
		filename = filename ?? { SCMIR.getTempDir +/+ "globalfeaturenorms.scmirZ" };
		archive = SCMIRZArchive.read(filename);
		globalfeaturenorms = archive.readItem;
		archive.close;
	}

	*findGlobalFeatureNorms { |filenamelist, featureinfo, normalizationtype = 0, filestart = 0, filedur = 0, numquantiles = 10, whichchannel|
		var e;
		var norms;
		var framesum = 0, framesumr;
		var temp1, temp2;
		var durations;
		var lastworking = 0;

		if(filenamelist[0].isInteger) {
			norms = filenamelist[1];
			durations = filenamelist[2];
			framesum = filenamelist[3];
		} {
			norms = nil ! (filenamelist.size);
			durations = 0.0 ! (filenamelist.size);

			filenamelist.do { |filename, j|
				[j, filename].postln;
				e = SCMIRAudioFile(filename, featureinfo, normalizationtype, filestart, filedur);
				e.extractFeatures(false, whichchannel: whichchannel);
				norms[j] = [e.normalize(e.featuredata, true), e.numframes];
				durations[j] = e.duration;
				framesum = framesum + e.numframes;
			};
		};

		switch(normalizationtype,
			0, {
				temp1 = norms[0][0][0];
				temp2 = norms[0][0][1];
				norms.do { |val|
					temp1 = min(val[0][0], temp1);
					temp2 = max(val[0][1], temp2);
				};
				globalfeaturenorms = [temp1, temp2];
			},
			1, {
				framesumr = 1.0 / framesum;
				temp1 = 0.0;
				temp2 = 0.0;
				norms.do { |val|
					temp1 = temp1 + (val[0][0] * val[1] * framesumr);
					temp2 = temp2 + (val[0][1] * val[1] * framesumr);
				};
				globalfeaturenorms = [temp1, temp2.sqrt];
			},
			2, {
				lastworking = 0;
				globalfeaturenorms = { [] } ! (norms[0][0][0].size);

				norms.do { |val|
					var rawdata = val[0][0];
					rawdata.do { |datapoints, i|
						if(datapoints.notNil) {
							globalfeaturenorms[i] = globalfeaturenorms[i] ++ datapoints;
						};
					};
				};

				globalfeaturenorms = globalfeaturenorms.collect { |datapoints, i|
					var results, iqr;
					("finding quartiles " ++ i).postln;
					if(datapoints.notNil, {
						results = SCMIR.prPercentile(datapoints, [0.25, 0.5, 0.75], true);
						iqr = results[2] - results[0];
						if(iqr < 0.000000001) { iqr = 1 };
						[results[1], iqr]
					}, nil)
				};

				globalfeaturenorms.do { |info, i|
					if(info.isNil) {
						globalfeaturenorms[i] = globalfeaturenorms[lastworking];
					} {
						lastworking = i;
					};
				};

				globalfeaturenorms = [
					globalfeaturenorms.collect { |val| val[0] },
					globalfeaturenorms.collect { |val| val[1] }
				];
			},
			{
				lastworking = 0;
				globalfeaturenorms = { [] } ! (norms[0][0][0].size);

				norms.do { |val|
					var rawdata = val[0][0];
					rawdata.do { |datapoints, i|
						if(datapoints.notNil) {
							globalfeaturenorms[i] = globalfeaturenorms[i] ++ datapoints;
						};
					};
				};

				globalfeaturenorms = globalfeaturenorms.collect { |datapoints, i|
					("finding quantile " ++ i).postln;
					if(datapoints.notNil, {
						SCMIR.prPercentile(datapoints, (1.0 / numquantiles) * (0, 1 .. numquantiles), true)
					}, nil)
				};

				globalfeaturenorms.do { |info, i|
					if(info.isNil) {
						globalfeaturenorms[i] = globalfeaturenorms[lastworking];
					} {
						lastworking = i;
					};
				};

				globalfeaturenorms = [globalfeaturenorms, []];
			}
		);

		^durations
	}

	*createARFF { |filename, numfeatures, classes|
		var file;

		filename = filename ?? { SCMIR.getTempDir +/+ "features.arff" };
		numfeatures = numfeatures ? 1;
		classes = classes ? ["class1", "class2"];

		file = File(filename, "w");
		file.write("@RELATION SCMIR\n");
		numfeatures.do { |i|
			file.write("@ATTRIBUTE" + i + "NUMERIC\n");
		};
		file.write("@ATTRIBUTE class {");
		classes.do { |class, i|
			file.write(class.asString);
			if((i + 1) < classes.size) {
				file.write(",");
			};
		};
		file.write("}\n");
		file.write("@DATA\n");
		^file
	}

	*saveArchive { |filename, datatosave|
		var a = SCMIRZArchive.write(filename);
		a.writeItem(datatosave);
		a.writeClose;
	}

	*loadArchive { |filename|
		var a = SCMIRZArchive.read(filename);
		var b = a.readItem;
		a.close;
		^b
	}
}
