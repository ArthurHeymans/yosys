/*
 *  yosys -- Yosys Open SYnthesis Suite
 *
 *  Copyright (C) 2012  Claire Xenia Wolf <claire@yosyshq.com>
 *
 *  Permission to use, copy, modify, and/or distribute this software for any
 *  purpose with or without fee is hereby granted, provided that the above
 *  copyright notice and this permission notice appear in all copies.
 *
 *  THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 *  WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 *  MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 *  ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 *  WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 *  ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 *  OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 *
 */

#include "kernel/register.h"
#include "kernel/celltypes.h"
#include "kernel/rtlil.h"
#include "kernel/log.h"

USING_YOSYS_NAMESPACE
PRIVATE_NAMESPACE_BEGIN

struct SynthGowinPass : public ScriptPass
{
	SynthGowinPass() : ScriptPass("synth_gowin", "synthesis for Gowin FPGAs") { }

	void on_register() override
	{
		target_register.emplace("gowin", Target{
			"Gowin",
			{
				{"gw1n", {
					"GW1N",
					{"+/gowin/cells_sim.v", "+/gowin/cells_xtra_gw1n.v"}
				}},
				{"gw2a", {
					"GW2A",
					{"+/gowin/cells_sim.v", "+/gowin/cells_xtra_gw2a.v"}
				}},
				{"gw5a", {
					"GW5A",
					{"+/gowin/cells_sim.v", "+/gowin/cells_xtra_gw5a.v"}
				}}
			}
		});
	}

	struct DSPRule {
		int a_maxwidth;
		int b_maxwidth;
		int a_minwidth;
		int b_minwidth;
		std::string prim;
	};

	const std::vector<DSPRule> dsp_rules = {
		{36, 36, 22, 22, "$__MUL36X36"},
		{18, 18, 10, 4, "$__MUL18X18"},
		{18, 18, 4, 10, "$__MUL18X18"},
		{9, 9, 4, 4, "$__MUL9X9"},
	};

	void help() override
	{
		//   |---v---|---v---|---v---|---v---|---v---|---v---|---v---|---v---|---v---|---v---|
		log("\n");
		log("    synth_gowin [options]\n");
		log("\n");
		log("This command runs synthesis for Gowin FPGAs. This work is experimental.\n");
		log("\n");
		log("    -top <module>\n");
		log("        use the specified module as top module (default='top')\n");
		log("\n");
		log("    -vout <file>\n");
		log("        write the design to the specified Verilog netlist file. writing of an\n");
		log("        output file is omitted if this parameter is not specified.\n");
		log("\n");
		log("    -json <file>\n");
		log("        write the design to the specified JSON netlist file. writing of an\n");
		log("        output file is omitted if this parameter is not specified.\n");
		log("        This disables features not yet supported by nexpnr-gowin.\n");
		log("\n");
		log("    -run <from_label>:<to_label>\n");
		log("        only run the commands between the labels (see below). an empty\n");
		log("        from label is synonymous to 'begin', and empty to label is\n");
		log("        synonymous to the end of the command list.\n");
		log("\n");
		log("    -nodffe\n");
		log("        do not use flipflops with CE in output netlist\n");
		log("\n");
		log("    -strict-gw5a-dffs\n");
		log("        use only DFFSE/DFFRE/DFFPE/DFFCE flipflops for the GW5A family\n");
		log("\n");
		log("    -nobram\n");
		log("        do not use BRAM cells in output netlist\n");
		log("\n");
		log("    -prefer-bram\n");
		log("        lower the cost of block RAM relative to distributed RAM\n");
		log("\n");
		log("    -nolutram\n");
		log("        do not use distributed RAM cells in output netlist\n");
		log("\n");
		log("    -noflatten\n");
		log("        do not flatten design before synthesis\n");
		log("\n");
		log("    -widelut\n");
		log("        use muxes to implement LUTs larger than LUT4s. This maps for depth\n");
		log("        and usually gives larger and slower designs than the default.\n");
		log("\n");
		log("    -nowidelut\n");
		log("        do not use muxes to implement LUTs larger than LUT4s (default)\n");
		log("\n");
		log("    -abc9-flow2, -abc9-flow3\n");
		log("        use the more expensive ABC9 flow2 or flow3 mapping script\n");
		log("\n");
		log("    -abc9-flow2-resyn\n");
		log("        use ABC9 flow2 followed by another resynthesis and mapping round\n");
		log("\n");
		log("    -abc9-wire-delay <picoseconds>\n");
		log("        set ABC9's estimated inter-LUT wire delay (default 500)\n");
		log("\n");
		log("    -noiopads\n");
		log("        do not emit IOB at top level ports\n");
		log("\n");
		log("    -noalu\n");
		log("        do not use ALU cells\n");
		log("\n");
		log("    -alu-min-width <width>\n");
		log("        map narrower arithmetic to LUTs instead of carry cells (default 3)\n");
		log("\n");
		log("    -no-rw-check\n");
		log("        marks all recognized read ports as \"return don't-care value on\n");
		log("        read/write collision\" (same result as setting the no_rw_check\n");
		log("        attribute on all memories).\n");
		log("\n");
		log("    -family <family>\n");
		log("        sets the gowin family to the specified value. The default is 'gw1n'.\n");
		log("		  The following families are supported:\n");
		log("        'gw1n', 'gw2a', 'gw5a'.\n");
		log("\n");
		log("    -setundef\n");
		log("        set undriven wires and parameters to zero\n");
		log("\n");
		log("    -nodsp\n");
		log("        do not infer DSP multipliers\n");
		log("\n");
		log("The following commands are executed by this synthesis command:\n");
		help_script();
		log("\n");
	}

	string top_opt, vout_file, json_file, family;
	int alu_min_width, abc9_wire_delay, abc9_flow;
	bool nobram, prefer_bram, nolutram, flatten, nodffe, strict_gw5a_dffs, widelut, noiopads, noalu, no_rw_check, setundef, nodsp;

	void clear_flags() override
	{
		family = "gw1n";
		top_opt = "-auto-top";
		vout_file = "";
		json_file = "";
		flatten = true;
		nobram = false;
		prefer_bram = false;
		nodffe = false;
		strict_gw5a_dffs = false;
		nolutram = false;
		widelut = false;
		abc9_flow = 0;
		abc9_wire_delay = 500;
		noiopads = false;
		noalu = false;
		alu_min_width = 3;
		no_rw_check = false;
		setundef = false;
		nodsp = false;
	}

	void execute(std::vector<std::string> args, RTLIL::Design *design) override
	{
		string run_from, run_to;
		clear_flags();

		size_t argidx;
		for (argidx = 1; argidx < args.size(); argidx++)
		{
			if (args[argidx] == "-top" && argidx+1 < args.size()) {
				top_opt = "-top " + args[++argidx];
				continue;
			}
			if (args[argidx] == "-vout" && argidx+1 < args.size()) {
				vout_file = args[++argidx];
				continue;
			}
			if (args[argidx] == "-json" && argidx+1 < args.size()) {
				json_file = args[++argidx];
				continue;
			}
			if (args[argidx] == "-family" && argidx+1 < args.size()) {
				family = args[++argidx];
				continue;
			}
			if (args[argidx] == "-run" && argidx+1 < args.size()) {
				size_t pos = args[argidx+1].find(':');
				if (pos == std::string::npos)
					break;
				run_from = args[++argidx].substr(0, pos);
				run_to = args[argidx].substr(pos+1);
				continue;
			}
			if (args[argidx] == "-retime") {
				// Removed: ABC9 does not support retiming.
				continue;
			}
			if (args[argidx] == "-nobram") {
				nobram = true;
				continue;
			}
			if (args[argidx] == "-prefer-bram") {
				prefer_bram = true;
				continue;
			}
			if (args[argidx] == "-nolutram" || /*deprecated*/args[argidx] == "-nodram") {
				nolutram = true;
				continue;
			}
			if (args[argidx] == "-nodffe") {
				nodffe = true;
				continue;
			}
			if (args[argidx] == "-strict-gw5a-dffs") {
				strict_gw5a_dffs = true;
				continue;
			}
			if (args[argidx] == "-noflatten") {
				flatten = false;
				continue;
			}
			if (args[argidx] == "-widelut") {
				widelut = true;
				continue;
			}
			if (args[argidx] == "-nowidelut") {
				widelut = false;
				continue;
			}
			if (args[argidx] == "-alu-min-width" && argidx+1 < args.size()) {
				const auto &value = args[++argidx];
				size_t end = 0;
				try {
					alu_min_width = std::stoi(value, &end);
				} catch (const std::exception &) {
					log_cmd_error("Invalid ALU minimum width '%s'.\n", value.c_str());
				}
				if (end != value.size() || alu_min_width < 1)
					log_cmd_error("Invalid ALU minimum width '%s'.\n", value.c_str());
				continue;
			}
			if (args[argidx] == "-abc9-wire-delay" && argidx+1 < args.size()) {
				const auto &value = args[++argidx];
				size_t end = 0;
				try {
					abc9_wire_delay = std::stoi(value, &end);
				} catch (const std::exception &) {
					log_cmd_error("Invalid ABC9 wire delay '%s'.\n", value.c_str());
				}
				if (end != value.size() || abc9_wire_delay < 0)
					log_cmd_error("Invalid ABC9 wire delay '%s'.\n", value.c_str());
				continue;
			}
			if (args[argidx] == "-abc9-flow2" || args[argidx] == "-abc9-flow3" || args[argidx] == "-abc9-flow2-resyn") {
				abc9_flow = args[argidx] == "-abc9-flow2" ? 2 : args[argidx] == "-abc9-flow3" ? 3 : 4;
				continue;
			}
			if (args[argidx] == "-noalu") {
				noalu = true;
				continue;
			}
			if (args[argidx] == "-abc9") {
				// Removed: ABC9 is on by default.
				continue;
			}
			if (args[argidx] == "-noabc9") {
				// Removed: ABC9 can't be disabled.
				continue;
			}
			if (args[argidx] == "-noiopads") {
				noiopads = true;
				continue;
			}
			if (args[argidx] == "-no-rw-check") {
				no_rw_check = true;
				continue;
			}
			if (args[argidx] == "-setundef") {
				setundef = true;
				continue;
			}
			if (args[argidx] == "-nodsp") {
				nodsp = true;
				continue;
			}
			break;
		}
		extra_args(args, argidx, design);

		if (!design->full_selection())
			log_cmd_error("This command only operates on fully selected designs!\n");

		log_header(design, "Executing SYNTH_GOWIN pass.\n");
		log_push();

		run_script(design, run_from, run_to);

		log_pop();
	}

	void script() override
	{
		std::string no_rw_check_opt = "";
		if (no_rw_check)
			no_rw_check_opt = " -no-rw-check";
		if (help_mode)
			no_rw_check_opt = " [-no-rw-check]";

		if (check_label("begin"))
		{
			run(stringf("read_verilog -specify -DTIMING=1 -lib%s +/gowin/cells_sim.v", family == "gw5a" ? " -D GOWIN_GW5A" : ""));
			run(stringf("read_verilog -specify -DTIMING=1 -lib +/gowin/cells_xtra_%s.v", help_mode ? "<family>" : family));
			run(stringf("hierarchy -check %s", help_mode ? "-top <top>" : top_opt));
		}

		if (check_label("coarse"))
		{
			run("proc");
			if (flatten || help_mode) {
				run("check");
				run("flatten", "(unless -noflatten)");
			}
			run("tribuf -logic");
			run("deminout");
			run("opt_expr");
			run("check");
			run("opt_clean");
			run("opt -nodffe -nosdff");
			run("fsm");
			run("opt");
			run("wreduce");
			run("peepopt");
			run("opt_clean");
			run("share");

			if (help_mode) {
				run("techmap -map +/mul2dsp.v [...]", "(unless -nodsp and if -family gw1n or gw2a)");
				run("techmap -map +/gowin/dsp_map.v", "(unless -nodsp and if -family gw1n or gw2a)");
			} else if (!nodsp && (family == "gw1n" || family == "gw2a")) {
				for (const auto &rule : dsp_rules) {
					run(stringf("techmap -map +/mul2dsp.v -D DSP_A_MAXWIDTH=%d -D DSP_B_MAXWIDTH=%d -D DSP_A_MINWIDTH=%d -D DSP_B_MINWIDTH=%d -D DSP_NAME=%s",
						rule.a_maxwidth, rule.b_maxwidth, rule.a_minwidth, rule.b_minwidth, rule.prim));
					run("chtype -set $mul t:$__soft_mul");
				}
				run("techmap -map +/gowin/dsp_map.v");
			}

			// Comparisons are cheaper in LUTs than in ALU carry chains.
			run("techmap -map +/cmp2lut.v -map +/cmp2lcu.v -D LUT_WIDTH=4");
			run("alumacc");
			run("opt");
			run("memory -nomap" + no_rw_check_opt);
			run("opt_clean");
		}

		if (check_label("map_ram"))
		{
			std::string args = "";
			if (help_mode)
				args += " [-D prefer_bram] [-no-auto-block] [-no-auto-distributed]";
			else {
				if (prefer_bram)
					args += " -D prefer_bram";
				if (nobram)
					args += " -no-auto-block";
				if (nolutram)
					args += " -no-auto-distributed";
			}
			run(stringf("memory_libmap -lib +/gowin/lutrams.txt -lib +/gowin/brams.txt%s", family == "gw5a" ? " -D gw5a" : "") + args, "(-no-auto-block if -nobram, -no-auto-distributed if -nolutram)");
			run(stringf("techmap -map +/gowin/lutrams_map.v -map +/gowin/brams_map%s.v", family == "gw5a" ? "_gw5a" : ""));
		}

		if (check_label("map_ffram"))
		{
			run("opt -fast -mux_undef -undriven -fine");
			run("memory_map");
			run("opt -undriven -fine");
		}

		if (check_label("map_gates"))
		{
			if (noalu) {
				run("techmap -map +/techmap.v");
			} else {
				run(stringf("techmap -map +/techmap.v -map +/gowin/arith_map.v -D GOWIN_ALU_MIN_WIDTH=%d", alu_min_width));
			}
			run("opt -fast");
			if (!noiopads || help_mode)
				run("iopadmap -bits -inpad IBUF O:I -outpad OBUF I:O "
					"-toutpad TBUF ~OEN:I:O -tinoutpad IOBUF ~OEN:O:I:IO A:top", "(unless -noiopads)");
		}

		if (check_label("map_ffs"))
		{
			run("opt_clean");
			if (family == "gw5a") {
				if (strict_gw5a_dffs) {
					run("dfflegalize -cell $_SDFFE_PP?P_ r -cell $_DFFE_PP?P_ r -cell $_DLATCH_?_ x -cell $_DLATCH_?P?_ x");
				} else {
					run("dfflegalize -cell $_DFF_?_ 0 -cell $_SDFFE_PP?P_ r -cell $_DFFE_PP?P_ r -cell $_DLATCH_?_ x -cell $_DLATCH_?P?_ x");
				}
			} else {
				if (nodffe)
					run("dfflegalize -cell $_DFF_?_ 0 -cell $_SDFF_?P?_ r -cell $_DFF_?P?_ r -cell $_DLATCH_?_ x -cell $_DLATCH_?P?_ x");
				else
					run("dfflegalize -cell $_DFF_?_ 0 -cell $_DFFE_?P_ 0 -cell $_SDFF_?P?_ r -cell $_SDFFE_?P?P_ r -cell $_DFF_?P?_ r -cell $_DFFE_?P?P_ r -cell $_DLATCH_?_ x -cell $_DLATCH_?P?_ x");
			}
			run("techmap -map +/gowin/cells_map.v");
			run("techmap -map +/gowin/cells_latch.v");
			run("opt_expr -mux_undef");
			run("simplemap");
		}

		if (check_label("map_luts"))
		{
			run("sort");
			run("read_verilog -icells -lib -specify -DTIMING=1 +/abc9_model.v");
			// Mapping for area gives smaller and, as it needs less routing,
			// usually also faster designs than mapping for depth.
			std::string abc_script = RTLIL::constpad.at(abc9_flow == 2 || abc9_flow == 4 ? "abc9.script.flow2" :
					abc9_flow == 3 ? "abc9.script.flow3" : "abc9.script.default.area");
			if (abc9_flow == 4)
				abc_script += "; &st; &syn2; &if {W} {D} {R} -v; &mfs";
			std::replace(abc_script.begin(), abc_script.end(), ' ', ',');
			if (help_mode) {
				run("abc9 -maxlut 4 -W 500 -script <area script>", "(unless -widelut or an alternate ABC9 flow)");
				run("abc9 -lut 4:8 -W 500", "(if -widelut and no alternate ABC9 flow)");
				run("abc9 -maxlut 4 -W 500 -script <alternate script>", "(if an alternate ABC9 flow and not -widelut)");
				run("abc9 -lut 4:8 -W 500 -script <alternate script>", "(if an alternate ABC9 flow and -widelut)");
			} else if (abc9_flow) {
				run(std::string("abc9 ") + (widelut ? "-lut 4:8" : "-maxlut 4") + stringf(" -W %d -script ", abc9_wire_delay) + abc_script);
			} else if (!widelut) {
				run(stringf("abc9 -maxlut 4 -W %d -script ", abc9_wire_delay) + abc_script);
			} else {
				// A LUT5 to LUT8 is built from 2 to 16 LUT4s and MUX2s, so its
				// area doubles with each input above four.
				run(stringf("abc9 -lut 4:8 -W %d", abc9_wire_delay));
			}
			run("clean");
		}

		if (check_label("map_cells"))
		{
			run("techmap -map +/gowin/cells_map.v");
			run("opt_lut_ins -tech gowin");
			if (setundef || help_mode)
				run("setundef -undriven -params -zero", "(only if -setundef)");
			run("hilomap -singleton -hicell VCC V -locell GND G");
			if (!vout_file.empty() || help_mode) // vendor output requires 1-bit wires
				run("splitnets -ports", "(only if -vout)");
			run("clean");
			run("autoname");
			run("simplemap t:$buf");
		}

		if (check_label("check"))
		{
			run("hierarchy -check");
			run("stat");
			run("check -noinit");
			run("blackbox =A:whitebox");
		}

		if (check_label("vout"))
		{
			if (!vout_file.empty() || help_mode)
				 run(stringf("write_verilog -simple-lhs -decimal -attr2comment -defparam -renameprefix gen %s",
						help_mode ? "<file-name>" : vout_file));
			if (!json_file.empty() || help_mode)
				 run(stringf("write_json %s",
						help_mode ? "<file-name>" : json_file));
		}
	}
} SynthGowinPass;

PRIVATE_NAMESPACE_END
