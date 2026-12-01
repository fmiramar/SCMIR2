// Parallel non-real-time feature extraction across CPU cores (cross-platform SCMIR2)

+ SCMIRAudioFile {

	extractFeaturesParallel { |normalize = true, useglobalnormalization = false, whichchannel, completionFunction, uniquenum, normstats = false|

		var onunixcmdcompletion;
		var featurehop = SCMIR.framehop;
		var score;
		var serveroptions;
		var temp;
		var ugenindex;
		var file;
		var def, defname, defpath;
		var nrtOutPath;

		SCMIR.checkUGens;

		("Extracting features for" + sourcepath).postln;

		uniquenum = uniquenum ?? {
			SCMIR.nrtanalysisuniquenum = (SCMIR.nrtanalysisuniquenum + 1) % (SCMIR.nrtanalysisuniquenumMax);
			SCMIR.nrtanalysisuniquenum
		};

		defname = (\SCMIRAudioFileFeatures ++ uniquenum).asSymbol;
		defpath = SynthDef.synthDefDir +/+ (defname.asString ++ ".scsyndef");

		featuresbysegments = false;

		def = SynthDef(defname, { arg playbufnum, length;
			var env, input, features, trig, featuresave;

			env = EnvGen.ar(Env([1, 1], [length]), doneAction: 2);
			input = if(whichchannel.isNil, {
				if(numChannels == 1, {
					PlayBuf.ar(1, playbufnum, BufRateScale.kr(playbufnum), 1, 0, 0);
				}, {
					Mix(PlayBuf.ar(numChannels, playbufnum, BufRateScale.kr(playbufnum), 1, 0, 0)) / numChannels;
				});
			}, {
				if(whichchannel >= 0) {
					PlayBuf.ar(1, playbufnum, BufRateScale.kr(playbufnum), 1, 0, 0);
				} {
					PlayBuf.ar(whichchannel.neg, playbufnum, BufRateScale.kr(playbufnum), 1, 0, 0);
				}
			});

			#features, trig = SCMIRAudioFile.resolveFeatures(input, featurehop, featureinfo);
			featuresave = FeatureSave.kr(features, trig);
		});

		def.children.do { |val| if(val.class == FeatureSave, { ugenindex = val.synthIndex }) };
		def.writeDefFile;

		analysisfilename = analysispath +/+ ("parallelNRT" ++ (uniquenum.asString) ++ "features.data");

		nrtOutPath = if(thisProcess.platform.name == \windows, {
			SCMIR.getTempDir +/+ ("SCMIR_NRToutput_" ++ uniquenum ++ ".wav")
		}, {
			SCMIR.nrtoutputfilename
		});

		score = [
			[0.0, [\d_recv, def.asBytes]],
			if(whichchannel.isNil, {
				[0.0, [\b_allocRead, 0, sourcepath, loadstart, loadframes]]
			}, {
				if(whichchannel >= 0) {
					[0.0, [\b_allocReadChannel, 0, sourcepath, loadstart, loadframes, whichchannel]]
				} {
					[0.0, [\b_allocRead, 0, sourcepath, loadstart, loadframes]]
				}
			}),
			[0.0, [\s_new, defname, 1000, 0, 0, \playbufnum, 0, \length, duration]],
			[0.01, [\u_cmd, 1000, ugenindex, "createfile", analysisfilename]],
			[duration, [\u_cmd, 1000, ugenindex, "closefile"]],
			[duration, [\c_set, 0, 0]]
		];

		serveroptions = ServerOptions.new;
		serveroptions.numOutputBusChannels = 1;
		serveroptions.verbosity = -2;

		{
			onunixcmdcompletion = { |result, pid|
				{
					SCMIR.safeDelete(defpath);
					SynthDescLib.global.removeAt(defname);

					file = SCMIRFile(analysisfilename, "rb");
					if(file.isOpen) {
						numframes = file.getInt32LE;
						temp = file.getInt32LE;
						if(numfeatures != temp) {
							"extract features: mismatch of expectations in number of features ".postln;
							[numfeatures, temp].postln;
						};

						temp = numframes * numfeatures;
						featuredata = FloatArray.newClear(temp);
						file.readLE(featuredata);

						if((featuredata.size) != temp) {
							file.close;
							featuredata = nil;
							SCMIR.clearResources;

							file = SCMIRFile(analysisfilename, "rb");
							file.getInt32LE;
							file.getInt32LE;

							featuredata = FloatArray.newClear(temp);
							file.readLE(featuredata);
						};

						file.close;
					} {
						"SCMIRAudioFile:extractFeaturesParallel failed to open %".format(analysisfilename).warn;
					};

					SCMIR.safeDelete(analysisfilename);

					if(normalize && (numframes.notNil) && (numframes >= 1)) {
						if(normstats) {
							featuredata = [this.normalize(featuredata, normstats), numframes];
						} {
							featuredata = this.normalize(featuredata, normstats, useglobalnormalization);
						};
					};

					"Feature extraction complete".postln;
					completionFunction.(result, pid, this);
				}.fork;
			};

			0.02.wait;

			Score.recordNRTSCMIRParallel(
				score,
				SCMIR.nrtanalysisfilename ++ uniquenum,
				nrtOutPath,
				nil, 44100, "WAV", "int16", serveroptions, "", nil,
				onunixcmdcompletion
			);
		}.fork;
	}
}
