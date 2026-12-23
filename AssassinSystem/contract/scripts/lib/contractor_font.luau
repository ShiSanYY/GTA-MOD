-- The Contractor app's letters (for contractor.luau): 95 glyphs, ASCII 32 to 126, on a 5 x 8
-- grid, as rectangles. Two characters a rectangle ("0" + x + 8 * y, then "0" + (width - 1) +
-- 8 * (height - 1)), a "!" after each glyph. They are the Drug Dealer mod's own letters
-- (drug_menu.luau), which its helper plugin draws too.
--
-- Gives back GLYPH[1..95], each glyph's rectangles as x, y, width, height one after the
-- other, and GN[1..95], how many rectangles each has. Glyph g is the character g + 31.
local FONT = "\z
	!2Pb0!1@3@!1`3`@4P4!2`93X3I2@0T0!09[9<0C0J0Q0X0!1188P8a1;0B0I0R0T0[0d0!11:0A0!A@30:0Z0c0!C@10:0Z0a0!\z
	:PI2@0D0P0T0!:PH4!Q1Z0a0!H4!Y9!<0C0J0Q0X0!8P<P12a2C0J0Q0!2`a290!`412<880K0R0Y0!04a2T8;0B0K0X0!3`P4:0A0H0!\z
	04@3L@a280X0!@HI2a221T890!04Q@<0C0J0!12I2a288<8P8T8!<H12I288a1[0!99Q9!99Q1Z0a0!30:0A0H0Q0Z0c0!@4P4!10:0C0L0S0Z0a0!\z
	12<880K0R0b0!<PJH12P8a280I0!8X<X12Q2!0`12I2a2<8T8!8P12a2<0\\0!0`D@11a1;0[0!0`13a3I2!0`13I2!8PLH12a2J1<0!\z
	0`4`I2!2`12a2!3Xa122X0!0`40;0B0I0R0[0d0!0`a3!0`4`B890;0!0`4`A0J0S0!8P<P12a2!0`12I2<8!8P<H12a1R0[0d0!\z
	0`12I2<8R0[0d0!13`3I288T8!2`04!0X4Xa2!0P4PY0[0b0!0X4XJ@a0c0!0848X8\\8A0C0J0Q0S0!0@4@R@I0K0!04`4<0C0J0Q0X0!\z
	1`21b1!80A0J0S0\\0!3`11a1!2090;0@0D0!`4!10:0C0!LHA2Q2a2X0!0`L@a2B1I0!A2H@a2\\0!4`H@a2A1K0!P4A2a2H@L0!\z
	9X21H2<0!a:DPA2H@!0`LHB1I0!BPa220A0!CPi130B0!0`C0J0Q0Z0c0!2`a210!@PLHJ8A0C0!@PLHB1I0!A2H@L@a2!@XA2L@a2!\z
	DXA2H@a2!@PB1I0L0!`3A2Q2H0\\0!1Xb1@2\\0!DP@Ha1[0!@@D@Y0[0b0!@HDHR8a0c0!@0D0I0K0R0Y0[0`0d0!@8D8Q0S0Z0a0h0!\z
	@4`4K0R0Y0!:8R830I0c0!2`!:8R810K0a0!A0H0J0L0S0!\z
	"
local GLYPH, GN = table.create(95), table.create(95, 0)
do
	local p, n = 1, #FONT
	for g = 1, 95 do
		local list = {}
		while p < n and string.byte(FONT, p) ~= 33 do
			local u, v = string.byte(FONT, p) - 48, string.byte(FONT, p + 1) - 48
			list[#list + 1] = u % 8
			list[#list + 1] = u // 8
			list[#list + 1] = v % 8 + 1
			list[#list + 1] = v // 8 + 1
			p += 2
		end
		GLYPH[g], GN[g] = list, #list // 4
		p += 1
	end
end

return { GLYPH = GLYPH, GN = GN }
