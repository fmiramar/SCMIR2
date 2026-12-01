// Binary file wrapper supporting Little and Big Endian with clear error reporting

SCMIRFile : File {

	classvar <>littleendian;

	*initClass {
		littleendian = true;
	}

	*new { arg pathName, mode;
		^super.new(pathName, mode).initSCMIRFile(pathName, mode);
	}

	initSCMIRFile { |path1, mode1|
		if(this.isOpen.not) {
			this.close;
			SCMIR.clearResources;
			this.open(path1, mode1);
		};
	}

	*testEndianness {
		var def, ugenindex;
		var testfilename, duration = 0.1;
		var auxfile, serveroptions;
		var temp, score;

		SCMIR.checkUGens;

		def = SynthDef(\SCMIREndianTest, {
			FeatureSave.kr(SinOsc.ar(0, 0.5pi), Impulse.kr(1));
		});

		def.children.do { |val| if(val.class == FeatureSave, { ugenindex = val.synthIndex }) };
		def.writeDefFile;

		testfilename = SCMIR.getTempDir +/+ "endiantest.data";

		score = [
			[0.0, [\d_recv, def.asBytes]],
			[0.0, [\s_new, \SCMIREndianTest, 1000, 0, 0]],
			[0.01, [\u_cmd, 1000, ugenindex, "createfile", testfilename]],
			[duration, [\u_cmd, 1000, ugenindex, "closefile"]],
			[duration, [\c_set, 0, 0]]
		];

		serveroptions = ServerOptions.new;
		serveroptions.numOutputBusChannels = 1;

		Score.recordNRTSCMIR(score, SCMIR.nrtanalysisfilename, SCMIR.nrtoutputfilename, nil, 44100, "WAV", "int16", serveroptions);

		auxfile = File(testfilename, "rb");
		auxfile.getInt32LE;
		temp = auxfile.getInt32LE;
		temp = (1 == temp);
		auxfile.close;
		SCMIR.safeDelete(testfilename);

		^temp
	}

	*setEndianness {
		littleendian = SCMIRFile.testEndianness();
	}

	getInt32LE { ^if(littleendian) { super.getInt32LE } { super.getInt32 } }
	getFloatLE { ^if(littleendian) { super.getFloatLE } { super.getFloat } }
	getDoubleLE { ^if(littleendian) { super.getDoubleLE } { super.getDouble } }
	putInt32LE { arg anInteger; ^if(littleendian) { super.putInt32LE(anInteger) } { super.putInt32(anInteger) } }
	putFloatLE { arg aFloat; ^if(littleendian) { super.putFloatLE(aFloat) } { super.putFloat(aFloat) } }
	readLE { arg buffer; ^if(littleendian) { super.readLE(buffer) } { super.read(buffer) } }
	writeLE { arg item; ^if(littleendian) { super.writeLE(item) } { super.write(item) } }
}
