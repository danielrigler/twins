Engine_twins : CroneEngine {
	classvar <vk, <gk, srcHash = 0;
	var s, vbus, gbus, dry, mem, voices, fx, bufs, live, count, gen, want, busy, peak, normOn = 1, liveGen = 0, lua, rx, stale;

	*initClass {
		vk = #[run, buf, norm, live, live_direct, mono, seek, seekn, keyn, speed, jitter, size, density, pitch_offset, pan, spread, volume, granular_gain, probability, subharmonics_1, subharmonics_2, subharmonics_3, overtones_1, overtones_2, smoothbass, pitch_mode, direction_mod, size_variation, amp_randomize, density_mod_amt, ratcheting_prob, env_select, pitch_random_prob, pitch_random_scale_type, pitch_lag, key_hold, key_gate, key_a, key_d, vel_amp, eq_low_gain, eq_mid_gain, eq_high_gain, eq_tilt, cutoff, hpf, lpf_gain, slices, glide];
		gk = #[report_rate, grain_budget, binaural, live_buffer_mix, master, limiter, width, monobass_mix, haas, rspeed,
			bitcrush_mix, bitcrush_rate, bitcrush_bits, bitcrush_mod,
			resonator_mix, resonator_type, resonator_decay, resonator_tone, resonator_f1, resonator_f2, resonator_f3, resonator_f4, resonator_f5,
			wavefold_mix, wavefold_drive, wavefold_sym,
			ringmod_mix, ringmod_rate, ringmod_sweep,
			sine_drive_wet,
			analogdrive_mix, analogdrive_drive, analogdrive_tone, analogdrive_mode, analogdrive_mod,
			fuzz_mix, fuzz_octave, fuzz_gain, fuzz_tone, fuzz_bias, fuzz_up,
			glitch_ratio, glitch_mix, glitch_min_length, glitch_max_length, glitch_maxstutters, glitch_reverse, glitch_pitch, glitch_gate, glitch_decay, glitch_r1, glitch_r2, glitch_r3, glitch_r4,
			ws_mix, ws_size, ws_repeat, ws_shuffle, ws_flip, ws_pitch, ws_skip, ws_melt, ws_grit,
			spec_mix, spec_blur, spec_thin, spec_scatter, spec_freeze, remap_mix, remap_stretch, remap_center,
			tape_mix, tp_in, tp_tilt, tp_shape, tp_flut, tp_speed, tp_bias, tp_bump, tp_freq, tp_out, reel_mix,
			wobble_mix, wobble_amp, wobble_rpm, flutter_amp, flutter_freq, flutter_var,
			genloss_mix, chew_depth, chew_freq, chew_variance, lossdegrade_mix, tape_pos,
			sub_mix, super_mix, sub_detune,
			shimmer_mix1, shimmer_mod1, shimmer_oct1, pitchv1, lowpass1, hipass1, fbDelay1, fb1,
			prism_mix, prism_tone, prism_color, prism_crisp, prism_motion, prism_ring,
			stchorus_mix, vibe_mix, vibe_drift, dimension_mix, ott_mix, max_high, max_low, bass_mix, bass_note, bass_range, bass_growl, bass_punch, bass_length, bass_glide,
			spiral_mix, spiral_bpm, spiral_div, spiral_feedback, spiral_rise, spiral_glide, spiral_span, spiral_tone, spiral_spin,
			halo_mix, halo_time, halo_fb, halo_depth, halo_rate, halo_sat, halo_tone, halo_lowcut,
			delay_mix, delay_time, delay_ratio, delay_feedback, delay_highpass, delay_lowpass, wiggle_rate, wiggle_depth, stereo, delay_duck,
			rev_mix, rev_sel, rev_series, rev_decay, rev_damp, rev_pre, rev_mdepth, rev_mrate, rev_freeze, rev_shim, rev_pos, rev_size,
			filter_pos, tilt_pos, tap];
		srcHash = this.fileHash;
	}

	*fileHash { ^{ File.use(this.filenameSymbol.asString, "r", { |f| f.readAllString }).hash }.try({ 0 }) }

	*new { |context, doneCallback| ^super.new(context, doneCallback) }

	vset { |v ...kv| s.sendMsg("/c_set", *kv.clump(2).collect({ |p| [vbus.index + (v * vk.size) + vk.indexOf(p[0]), p[1]] }).flat) }

	gset { |key, x| s.sendMsg("/c_set", gbus.index + gk.indexOf(key), x) }

	bump { |v, k| count[k][v] = count[k][v] + 1; ^count[k][v] }

	norm { |v| ^if((normOn == 1) and: { live[v].isNil }, { 0.5012 / peak[v].max(0.001) }, { 1 }) }

	freeBuf { |v| if(bufs[v].notNil, { bufs[v].free; bufs[v] = nil }) }

	tape { ^"/home/we/dust/audio/tape/twins/" }

	read { |v, path|
		path = path.asString;
		if(File.exists(path), {
			gen[v] = gen[v] + 1;
			want[v] = path;
			if(busy[v].not, { busy[v] = true; fork { while({ want[v].notNil }, { { this.load(v) }.try({ |e| e.reportError; want[v] = nil }) }); busy[v] = false } });
		});
	}

	load { |v|
		var path = want[v], g = gen[v], sf = SoundFile.openRead(path), ch, n, b, x, old, c = Condition.new, pk;
		want[v] = nil;
		if(sf.isNil, { ^nil });
		ch = sf.numChannels.clip(1, 2);
		n = sf.numFrames.min(16777216);
		sf.close;
		if((n < 1) or: { g != gen[v] }, { ^nil });
		if((n * ch) > 8388608, { this.vset(v, \buf, -1); s.sync; this.freeBuf(v) });
		b = Buffer.new(s, n, ch);
		b.allocReadChannel(path, 0, n, (0..(ch - 1)));
		x = Buffer.alloc(s, 32);
		s.sync;
		s.sendMsg("/b_gen", x.bufnum, "twpeaks", b.bufnum, 30);
		s.sync;
		x.getn(0, 30, { |v| pk = v; c.unhang });
		c.hang;
		x.free;
		if(g != gen[v], { ^b.free });
		old = bufs[v];
		bufs[v] = b;
		live[v] = nil;
		peak[v] = pk.maxItem;
		this.vset(v, \live, 0, \live_direct, 0, \buf, b.bufnum, \norm, this.norm(v), \seekn, this.bump(v, \seekn), \run, 1);
		lua.sendMsg("/twins/waveform", v, *pk);
		lua.sendMsg("/twins/duration", v, n / sf.sampleRate);
		s.sync;
		if(old.notNil, { old.free });
	}

	halt { |v| gen[v] = gen[v] + 1; want[v] = nil; this.vset(v, \run, 0, \live, 0, \buf, -1) }

	bounce { |mode, dur, name, pre, xf|
		fork {
			var src = switch(mode, 1, { [[context.out_b.index, -1]] }, 2, { [[0, -1], [1, -1]] }, { [[0, 1]] });
			var sfx = if(mode == 2, ["_1", "_2"], [""]), b, syn;
			var bus = { |i| case { i < 0 } { dry.index } { mode == 1 } { i } { dry.index + (i * 4) + 2 } };
			b = src.collect({ Buffer.alloc(s, (s.sampleRate * dur).round.asInteger, 2) });
			File.mkdir(this.tape);
			if(mode != 1, { this.gset(\tap, 1 + pre) });
			s.sync;
			0.1.wait;
			syn = src.collect({ |r, i| Synth.tail(context.xg, \twbounce, [\buf, b[i], \a, bus.(r[0]), \b, bus.(r[1]), \mono2, (r[1] >= 0).binaryValue, \xf, xf]) });
			(dur + xf.clip(0.005, dur) + 0.2).wait;
			b.do({ |x, i| x.write(this.tape ++ name ++ sfx[i] ++ ".wav", "WAV", "float") });
			s.sync;
			this.gset(\tap, 0);
			syn.do(_.free);
			b.do(_.free);
			lua.sendMsg("/twins/bounce_done", mode);
		};
	}

	liveAlloc { |len|
		var g = liveGen = liveGen + 1;
		fork {
			var n = Array.fill(2, { Buffer.alloc(s, (s.sampleRate * len).round.asInteger, 2) }), old = count[\lbuf];
			s.sync;
			if(g == liveGen, {
				count[\lbuf] = n;
				2.do({ |v| if(live[v].notNil, { this.vset(v, \buf, n[v].bufnum, \seekn, this.bump(v, \seekn)) }) });
				s.sync;
			}, { old = n });
			old.do({ |b| if(b.notNil, { b.free }) });
		};
	}

	alloc {
		s = context.server;
		lua = NetAddr("127.0.0.1", 10111);
		stale = srcHash != this.class.fileHash;
		if([\TwinVoice, \TwinFx].any({ |c| c.asClass.isNil }), { "twins: plugin classes missing, restart norns".error; this.addCommand(\hello, "", { lua.sendMsg("/twins/hello", 1) }); ^this });
		bufs = [nil, nil]; live = [nil, nil]; gen = [0, 0]; want = [nil, nil]; busy = [false, false]; peak = [1, 1];
		count = (seekn: [0, 0], keyn: [0, 0], lbuf: Array.fill(2, { Buffer.alloc(s, s.sampleRate * 3, 2) }));
		vbus = Bus.control(s, vk.size * 2);
		gbus = Bus.control(s, gk.size + 32);
		dry = Bus.audio(s, 8);
		mem = Array.fill(3, { |i| Buffer.alloc(s, [32768, 32768, 3538944][i], 1) });
		s.sendMsg("/c_fill", vbus.index, vk.size * 2, 0, gbus.index, gk.size + 32, 0);
		2.do({ |v| this.vset(v, \buf, -1, \norm, 1, \vel_amp, 1, \key_hold, 1, \size, 0.5, \density, 5, \pitch_offset, 1, \granular_gain, 1, \probability, 1, \smoothbass, 1, \cutoff, 20000, \hpf, 20) });
		[\report_rate, 30, \grain_budget, 128, \live_buffer_mix, 1, \master, 1, \width, 1, \filter_pos, 1, \tilt_pos, 1].pairsDo({ |k, x| this.gset(k, x) });
		SynthDef(\twvoice, { |v, vb, gb, mem, out, dry|
			var x = TwinVoice.ar(SoundIn.ar([0, 1]), v, vb, gb, mem);
			Out.ar(dry, x);
			Out.ar(out, x[0..1]);
		}).add;
		SynthDef(\twfx, { |gb, vb, mem, out, dry| ReplaceOut.ar(out, TwinFx.ar(In.ar(out, 2), In.ar(dry, 8), gb, vb, mem)) }).add;
		SynthDef(\twbounce, { |buf, a, b, mono2 = 0, xf = 0.005|
			var n = BufFrames.ir(buf), x = (xf.clip(0.005, BufDur.ir(buf)) * SampleRate.ir).round;
			var i = Phasor.ar(0, 1, 0, n * 4), w = Select.ar(i >= n, [i, (i - n).min(x)]), f = ((i - n) / x).clip(0, 1) * 0.5pi;
			var sig = In.ar(a, 2) + (In.ar(b, 2) * mono2), was = BufRd.ar(2, buf, w, 0, 1);
			PauseSelf.kr(A2K.kr(i >= (n + x)));
			BufWr.ar((sig * f.cos) + (was * f.sin), buf, w, 0);
		}).add;
		s.sync;
		voices = Array.fill(2, { |v| Synth.tail(context.xg, \twvoice, [\v, v, \vb, vbus.index + (v * vk.size), \gb, gbus.index, \mem, mem[v].bufnum, \out, context.out_b.index, \dry, dry.index + (v * 4)]) });
		fx = Synth.tail(context.xg, \twfx, [\gb, gbus.index, \vb, vbus.index, \mem, mem[2].bufnum, \out, context.out_b.index, \dry, dry.index]);

		vk.drop(9).do({ |k, i| this.addCommand(k, "if", { |m| s.sendMsg("/c_set", vbus.index + ((m[1] - 1) * vk.size) + i + 9, m[2]) }) });
		gk.do({ |k, i| this.addCommand(k, "f", { |m| s.sendMsg("/c_set", gbus.index + i, m[1]) }) });
		this.addCommand(\glitch_ratios, "ffff", { |m| s.sendMsg("/c_setn", gbus.index + gk.indexOf(\glitch_r1), 4, *m[1..4]) });
		this.addCommand(\resonator_freqs, "fffff", { |m| s.sendMsg("/c_setn", gbus.index + gk.indexOf(\resonator_f1), 5, *m[1..5]) });
		this.addCommand(\key_ad, "iff", { |m| this.vset(m[1] - 1, \key_a, m[2], \key_d, m[3]) });
		this.addCommand(\key_grain, "i", { |m| this.vset(m[1] - 1, \keyn, this.bump(m[1] - 1, \keyn)) });
		this.addCommand(\seek, "if", { |m| this.vset(m[1] - 1, \seek, m[2], \seekn, this.bump(m[1] - 1, \seekn)) });
		this.addCommand(\reseek, "i", { |m| this.vset(m[1] - 1, \seekn, this.bump(m[1] - 1, \seekn)) });
		this.addCommand(\voice_run, "ii", { |m| this.vset(m[1] - 1, \run, m[2]) });
		this.addCommand(\run_voice, "ii", { |m| var v = m[1] - 1; if(m[2] == 1, { this.vset(v, \seekn, this.bump(v, \seekn), \run, 1) }, { this.vset(v, \run, 0) }) });
		this.addCommand(\pause_voice, "i", { |m| this.halt(m[1] - 1) });
		this.addCommand(\read, "is", { |m| this.read(m[1] - 1, m[2]) });
		this.addCommand(\norm_load, "i", { |m| normOn = m[1]; 2.do({ |v| this.vset(v, \norm, this.norm(v)) }) });
		this.addCommand(\set_live_input, "ii", { |m|
			var v = m[1] - 1;
			if(m[2] == 1, {
				gen[v] = gen[v] + 1; want[v] = nil; live[v] = true;
				this.vset(v, \buf, count[\lbuf][v].bufnum, \norm, 1, \live, 1, \seekn, this.bump(v, \seekn), \run, 1);
			}, { this.vset(v, \live, 0) });
		});
		this.addCommand(\live_direct, "ii", { |m| if(m[2] == 1, { this.vset(m[1] - 1, \live, 0, \live_direct, 1) }, { this.vset(m[1] - 1, \live_direct, 0) }) });
		this.addCommand(\live_mono, "ii", { |m| this.vset(m[1] - 1, \mono, m[2]) });
		this.addCommand(\live_buffer_length, "f", { |m| this.liveAlloc(m[1]) });
		this.addCommand(\save_live_buffer, "is", { |m| var v = m[1] - 1; fork { File.mkdir(this.tape); count[\lbuf][v].write(this.tape ++ m[2], "WAV", "float"); s.sync; lua.sendMsg("/twins/save_complete", v) } });
		this.addCommand(\bounce, "ifsif", { |m| this.bounce(m[1], m[2], m[3].asString, m[4], m[5]) });
		this.addCommand(\unload_all, "", { 2.do({ |v| this.halt(v); live[v] = nil }); fork { s.sync; 2.do({ |v| this.freeBuf(v); count[\lbuf][v].zero }) } });
		this.addCommand(\hello, "", { lua.sendMsg("/twins/hello", stale.binaryValue) });
		rx = OSCFunc({ |m| lua.sendMsg("/twins/state", *m[3..]) }, '/twst', s.addr);
	}

	free {
		if(rx.notNil, { rx.free });
		([fx, voices, vbus, gbus, dry, mem, bufs] ++ [count !? { count[\lbuf] }]).flat.do({ |x| if(x.notNil, { x.free }) });
	}
}
