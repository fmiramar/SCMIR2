// Lightweight self-contained 2D float matrix for SCMIR2 (removes external MathLib Quark dependency)

SCMIRMatrix {
	var <rows, <cols, <array;

	*newClear { |rows = 1, cols = 1|
		^super.newCopyArgs(rows, cols, FloatArray.fill(rows * cols, 0.0))
	}

	*withFlatArray { |rows, cols, flatArray|
		var data = FloatArray.newClear(rows * cols);
		(rows * cols).do { |i|
			data[i] = (flatArray[i] ? 0.0).asFloat;
		};
		^super.newCopyArgs(rows, cols, data)
	}

	at { |r, c|
		^array[(r * cols) + c]
	}

	put { |r, c, val|
		array[(r * cols) + c] = val.asFloat;
	}

	putCol { |c, colValues|
		rows.do { |r|
			array[(r * cols) + c] = (colValues[r] ? 0.0).asFloat;
		};
	}

	getCol { |c|
		^Array.fill(rows, { |r| array[(r * cols) + c] })
	}

	getRow { |r|
		var base = r * cols;
		^Array.fill(cols, { |c| array[base + c] })
	}

	flop {
		var result = SCMIRMatrix.newClear(cols, rows);
		rows.do { |r|
			var base = r * cols;
			cols.do { |c|
				result.put(c, r, array[base + c]);
			};
		};
		^result
	}

	* { |that|
		var result, vec;
		if(that.isKindOf(SCMIRMatrix)) {
			if(cols != that.rows) {
				Error("SCMIRMatrix:* dimension mismatch (%x% vs %x%)".format(rows, cols, that.rows, that.cols)).throw;
			};
			result = SCMIRMatrix.newClear(rows, that.cols);
			rows.do { |r|
				var rBase = r * cols;
				that.cols.do { |c|
					var sum = 0.0;
					cols.do { |k|
						sum = sum + (array[rBase + k] * that.at(k, c));
					};
					result.put(r, c, sum);
				};
			};
			^result
		};
		if(that.isNumber) {
			^SCMIRMatrix.withFlatArray(rows, cols, array * that)
		};
		if(that.isKindOf(SequenceableCollection)) {
			vec = SCMIRMatrix.withFlatArray(that.size, 1, that);
			^(this * vec).getCol(0)
		};
		^this.performBinaryOpOnSomething('*', that)
	}

	asArray {
		^Array.fill(rows, { |r| this.getRow(r) })
	}

	printOn { |stream|
		stream << "SCMIRMatrix(" << rows << ", " << cols << ", " << this.asArray << ")";
	}
}
