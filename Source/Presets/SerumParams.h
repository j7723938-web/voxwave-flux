// Serum 1 parameter table (299 entries): name, display min, display max, factory default.
// Generated from serum2vital/serum_params.py (btesser/serum2vital, GPLv3, commit b67d9d3),
// which lists Serum's own SYParameters table of build 1.334. Do not edit by hand.
#pragma once

namespace flux::serum
{
struct ParamSpec { const char* name; float min, max, defaultValue; };

inline constexpr ParamSpec params[] = {
    { "MasterVol", 0.0f, 100.0f, 70.0f },   // 0
    { "A Vol", 0.0f, 100.0f, 75.0f },   // 1
    { "A Pan", -50.0f, 50.0f, 0.0f },   // 2
    { "A Octave", -4.0f, 4.0f, 0.0f },   // 3
    { "A Semi", -12.0f, 12.0f, 0.0f },   // 4
    { "A Fine", -100.0f, 100.0f, 0.0f },   // 5
    { "A Unison", 0.0f, 16.0f, 0.0f },   // 6
    { "A UniDet", 0.0f, 1.0f, 0.5f },   // 7
    { "A UniBlend", 0.0f, 100.0f, 75.0f },   // 8
    { "A Warp", 0.0f, 1.0f, 0.0f },   // 9
    { "A CoarsePit", 0.0f, 1.0f, 0.5f },   // 10
    { "A WTPos", 1.0f, 256.0f, 1.0f },   // 11
    { "A RandPhase", 0.0f, 100.0f, 100.0f },   // 12
    { "A Phase", 0.0f, 1.0f, 0.5f },   // 13
    { "B Vol", 0.0f, 100.0f, 75.0f },   // 14
    { "B Pan", -50.0f, 50.0f, 0.0f },   // 15
    { "B Octave", -4.0f, 4.0f, 0.0f },   // 16
    { "B Semi", -12.0f, 12.0f, 0.0f },   // 17
    { "B Fine", -100.0f, 100.0f, 0.0f },   // 18
    { "B Unison", 0.0f, 16.0f, 0.0f },   // 19
    { "B UniDet", 0.0f, 1.0f, 0.5f },   // 20
    { "B UniBlend", 0.0f, 100.0f, 75.0f },   // 21
    { "B Warp", 0.0f, 1.0f, 0.0f },   // 22
    { "B CoarsePit", 0.0f, 1.0f, 0.5f },   // 23
    { "B WTPos", 1.0f, 256.0f, 1.0f },   // 24
    { "B RandPhase", 0.0f, 100.0f, 100.0f },   // 25
    { "B Phase", 0.0f, 1.0f, 0.5f },   // 26
    { "Noise Level", 0.0f, 100.0f, 25.0f },   // 27
    { "Noise Pitch", 0.0f, 100.0f, 50.0f },   // 28
    { "Noise Fine", -1.0f, 1.0f, 0.0f },   // 29
    { "Noise Pan", -50.0f, 50.0f, 0.0f },   // 30
    { "Noise RandPhase", 0.0f, 100.0f, 0.0f },   // 31
    { "Noise Phase", 0.0f, 100.0f, 0.0f },   // 32
    { "Sub Osc Level", 0.0f, 100.0f, 75.0f },   // 33
    { "Sub Osc Pan", -50.0f, 50.0f, 0.0f },   // 34
    { "Env1 Atk", 0.0f, 1.0f, 0.11f },   // 35
    { "Env1 Hold", 0.0f, 1.0f, 0.0f },   // 36
    { "Env1 Dec", 0.0f, 1.0f, 0.5f },   // 37
    { "Env1 Sus", 0.0f, 1.0f, 1.0f },   // 38
    { "Env1 Rel", 0.0f, 1.0f, 0.215f },   // 39
    { "OscA>Fil", 0.0f, 1.0f, 1.0f },   // 40
    { "OscB>Fil", 0.0f, 1.0f, 0.0f },   // 41
    { "OscN>Fil", 0.0f, 1.0f, 0.0f },   // 42
    { "OscS>Fil", 0.0f, 1.0f, 0.0f },   // 43
    { "Fil Type", 0.0f, 1.0f, 0.0113636f },   // 44
    { "Fil Cutoff", 0.0f, 1.0f, 0.5f },   // 45
    { "Fil Reso", 0.0f, 100.0f, 10.0f },   // 46
    { "Fil Driv", 0.0f, 100.0f, 0.0f },   // 47
    { "Fil Var", 0.0f, 100.0f, 0.0f },   // 48
    { "Fil Mix", 0.0f, 100.0f, 100.0f },   // 49
    { "Fil Stereo", 0.0f, 100.0f, 50.0f },   // 50
    { "Env2 Atk", 0.0f, 1.0f, 0.11f },   // 51
    { "Env2 Hld", 0.0f, 1.0f, 0.0f },   // 52
    { "Env2 Dec", 0.0f, 1.0f, 0.5f },   // 53
    { "Env2 Sus", 0.0f, 100.0f, 100.0f },   // 54
    { "Env2 Rel", 0.0f, 1.0f, 0.215f },   // 55
    { "Env3 Atk", 0.0f, 1.0f, 0.11f },   // 56
    { "Env3 Hld", 0.0f, 1.0f, 0.0f },   // 57
    { "Env3 Dec", 0.0f, 1.0f, 0.5f },   // 58
    { "Env3 Sus", 0.0f, 100.0f, 100.0f },   // 59
    { "Env3 Rel", 0.0f, 1.0f, 0.215f },   // 60
    { "LFO1Rate", 0.0f, 1.0f, 0.5f },   // 61
    { "LFO2Rate", 0.0f, 1.0f, 0.5f },   // 62
    { "LFO3Rate", 0.0f, 1.0f, 0.5f },   // 63
    { "LFO4Rate", 0.0f, 1.0f, 0.5f },   // 64
    { "PortTime", 0.0f, 1.0f, 0.0f },   // 65
    { "PortCurve", -100.0f, 100.0f, 0.0f },   // 66
    { "Chaos1 BPM", 0.0f, 1.0f, 0.0f },   // 67
    { "Chaos2 BPM", 0.0f, 1.0f, 0.0f },   // 68
    { "Chaos1 Rate", 0.0f, 1.0f, 0.251189f },   // 69
    { "Chaos2 Rate", 0.0f, 1.0f, 0.251189f },   // 70
    { "A curve1", 0.0f, 100.0f, 50.0f },   // 71
    { "D curve1", 0.0f, 100.0f, 67.0f },   // 72
    { "R curve1", 0.0f, 100.0f, 67.0f },   // 73
    { "A curve2", 0.0f, 100.0f, 50.0f },   // 74
    { "D curve2", 0.0f, 100.0f, 67.0f },   // 75
    { "R curve2", 0.0f, 100.0f, 67.0f },   // 76
    { "A curve3", 0.0f, 100.0f, 50.0f },   // 77
    { "D curve3", 0.0f, 100.0f, 67.0f },   // 78
    { "R curve3", 0.0f, 100.0f, 67.0f },   // 79
    { "Mast.Tun", 0.0f, 0.0f, 0.0f },   // 80
    { "Verb Wet", 0.0f, 100.0f, 33.0f },   // 81
    { "VerbSize", 0.0f, 100.0f, 33.0f },   // 82
    { "VerbDecay", 0.8f, 12.0f, 2.144f },   // 83
    { "VerbLoCt", 0.0f, 100.0f, 0.0f },   // 84
    { "VerbSpinRate", 0.0f, 100.0f, 25.0f },   // 85
    { "VerbHiCt", 0.0f, 100.0f, 50.0f },   // 86
    { "VerbSpinDepth", 0.0f, 100.0f, 20.0f },   // 87
    { "EQ FrqL", 0.0f, 1.0f, 0.333f },   // 88
    { "EQ FrqH", 0.0f, 1.0f, 0.666f },   // 89
    { "EQ Q L", 0.0f, 100.0f, 60.0f },   // 90
    { "EQ Q H", 0.0f, 100.0f, 60.0f },   // 91
    { "EQ VolL", -24.0f, 24.0f, 0.0f },   // 92
    { "EQ VolH", -24.0f, 24.0f, 0.0f },   // 93
    { "EQ TypL", 0.0f, 1.0f, 0.0f },   // 94
    { "EQ TypH", 0.0f, 1.0f, 0.0f },   // 95
    { "Dist_Wet", 0.0f, 100.0f, 100.0f },   // 96
    { "Dist_Drv", 0.0f, 100.0f, 25.0f },   // 97
    { "Dist_L/B/H", 0.0f, 100.0f, 0.0f },   // 98
    { "Dist_Mode", 0.0f, 1.0f, 0.0f },   // 99
    { "Dist_Freq", 0.0f, 1.0f, 0.5f },   // 100
    { "Dist_BW", 0.0f, 1.0f, 0.5f },   // 101
    { "Dist_PrePost", 0.0f, 1.0f, 0.0f },   // 102
    { "Flg_Wet", 0.0f, 100.0f, 100.0f },   // 103
    { "Flg_BPM_Sync", 0.0f, 1.0f, 0.0f },   // 104
    { "Flg_Rate", 0.0f, 1.0f, 0.25f },   // 105
    { "Flg_Dep", 0.0f, 100.0f, 100.0f },   // 106
    { "Flg_Feed", 0.0f, 100.0f, 50.0f },   // 107
    { "Flg_Stereo", 0.0f, 360.0f, 180.0f },   // 108
    { "Phs_Wet", 0.0f, 100.0f, 100.0f },   // 109
    { "Phs_BPM_Sync", 0.0f, 1.0f, 0.0f },   // 110
    { "Phs_Rate", 0.0f, 1.0f, 0.25f },   // 111
    { "Phs_Dpth", 0.0f, 100.0f, 50.0f },   // 112
    { "Phs_Frq", 0.0f, 1.0f, 0.5f },   // 113
    { "Phs_Feed", 0.0f, 100.0f, 80.0f },   // 114
    { "Phs_Stereo", 0.0f, 360.0f, 180.0f },   // 115
    { "Cho_Wet", 0.0f, 100.0f, 50.0f },   // 116
    { "Cho_BPM_Sync", 0.0f, 1.0f, 0.0f },   // 117
    { "Cho_Rate", 0.0f, 1.0f, 0.25f },   // 118
    { "Cho_Dly", 0.0f, 1.0f, 0.5f },   // 119
    { "Cho_Dly2", 0.0f, 1.0f, 0.0f },   // 120
    { "Cho_Dep", 0.0f, 1.0f, 1.0f },   // 121
    { "Cho_Feed", 0.0f, 1.0f, 0.1f },   // 122
    { "Cho_Filt", 0.0f, 1.0f, 0.5f },   // 123
    { "Dly_Wet", 0.0f, 100.0f, 30.0f },   // 124
    { "Dly_Freq", 0.0f, 1.0f, 0.5f },   // 125
    { "Dly_BW", 0.8f, 8.2f, 6.8f },   // 126
    { "Dly_BPM_Sync", 0.0f, 1.0f, 1.0f },   // 127
    { "Dly_Link", 0.0f, 1.0f, 0.0f },   // 128
    { "Dly_TimL", 0.0f, 1.0f, 0.625f },   // 129
    { "Dly_TimR", 0.0f, 1.0f, 0.625f },   // 130
    { "Dly_Mode", 0.0f, 1.0f, 0.0f },   // 131
    { "Dly_Feed", 0.0f, 100.0f, 40.0f },   // 132
    { "Dly_Off L", 0.0f, 1.0f, 0.5f },   // 133
    { "Dly_Off R", 0.0f, 1.0f, 0.5f },   // 134
    { "Cmp_Thr", 0.0f, 1.0f, 0.5f },   // 135
    { "Cmp_Rat", 0.0f, 1.0f, 0.75f },   // 136
    { "Cmp_Att", 0.0f, 1.0f, 0.3f },   // 137
    { "Cmp_Rel", 0.0f, 1.0f, 0.3f },   // 138
    { "CmpGain", 0.0f, 1.0f, 0.0f },   // 139
    { "CmpMBnd", 0.0f, 1.0f, 0.0f },   // 140
    { "FX Fil Wet", 0.0f, 100.0f, 100.0f },   // 141
    { "FX Fil Type", 0.0f, 1.0f, 0.0f },   // 142
    { "FX Fil Freq", 0.0f, 1.0f, 0.5f },   // 143
    { "FX Fil Reso", 0.0f, 100.0f, 0.0f },   // 144
    { "FX Fil Drive", 0.0f, 100.0f, 0.0f },   // 145
    { "FX Fil Var", 0.0f, 100.0f, 0.0f },   // 146
    { "Hyp_Wet", 0.0f, 100.0f, 50.0f },   // 147
    { "Hyp_Rate", 0.0f, 1.0f, 0.4f },   // 148
    { "Hyp_Detune", 0.0f, 100.0f, 25.0f },   // 149
    { "Hyp_Unison", 0.0f, 1.0f, 0.571429f },   // 150
    { "Hyp_Retrig", 0.0f, 1.0f, 0.0f },   // 151
    { "HypDim_Size", 0.0f, 100.0f, 50.0f },   // 152
    { "HypDim_Mix", 0.0f, 100.0f, 0.0f },   // 153
    { "Dist Enable", 0.0f, 1.0f, 0.0f },   // 154
    { "Flg Enable", 0.0f, 1.0f, 0.0f },   // 155
    { "Phs Enable", 0.0f, 1.0f, 0.0f },   // 156
    { "Cho Enable", 0.0f, 1.0f, 0.0f },   // 157
    { "Dly Enable", 0.0f, 1.0f, 0.0f },   // 158
    { "Comp Enable", 0.0f, 1.0f, 0.0f },   // 159
    { "Rev Enable", 0.0f, 1.0f, 0.0f },   // 160
    { "EQ Enable", 0.0f, 1.0f, 0.0f },   // 161
    { "FX Fil Enable", 0.0f, 1.0f, 0.0f },   // 162
    { "Hyp Enable", 0.0f, 1.0f, 0.0f },   // 163
    { "OscAPitchTrack", 0.0f, 1.0f, 1.0f },   // 164
    { "OscBPitchTrack", 0.0f, 1.0f, 1.0f },   // 165
    { "Bend U", -24.0f, 24.0f, 2.0f },   // 166
    { "Bend D", -24.0f, 24.0f, -2.0f },   // 167
    { "WarpOscA", 0.0f, 1.0f, 0.0f },   // 168
    { "WarpOscB", 0.0f, 1.0f, 0.0f },   // 169
    { "SubOscShape", 0.0f, 1.0f, 0.0f },   // 170
    { "SubOscOctave", -4.0f, 4.0f, 0.0f },   // 171
    { "A Uni LR", 0.0f, 100.0f, 100.0f },   // 172
    { "B Uni LR", 0.0f, 100.0f, 100.0f },   // 173
    { "A Uni Warp", -100.0f, 100.0f, 0.0f },   // 174
    { "B Uni Warp", -100.0f, 100.0f, 0.0f },   // 175
    { "A Uni WTPos", -100.0f, 100.0f, 0.0f },   // 176
    { "B Uni WTPos", -100.0f, 100.0f, 0.0f },   // 177
    { "A Uni Stack", 0.0f, 1.0f, 0.0f },   // 178
    { "B Uni Stack", 0.0f, 1.0f, 0.0f },   // 179
    { "Mod 1 amt", -100.0f, 100.0f, 0.0f },   // 180
    { "Mod 1 out", 0.0f, 100.0f, 100.0f },   // 181
    { "Mod 2 amt", -100.0f, 100.0f, 0.0f },   // 182
    { "Mod 2 out", 0.0f, 100.0f, 100.0f },   // 183
    { "Mod 3 amt", -100.0f, 100.0f, 0.0f },   // 184
    { "Mod 3 out", 0.0f, 100.0f, 100.0f },   // 185
    { "Mod 4 amt", -100.0f, 100.0f, 0.0f },   // 186
    { "Mod 4 out", 0.0f, 100.0f, 100.0f },   // 187
    { "Mod 5 amt", -100.0f, 100.0f, 0.0f },   // 188
    { "Mod 5 out", 0.0f, 100.0f, 100.0f },   // 189
    { "Mod 6 amt", -100.0f, 100.0f, 0.0f },   // 190
    { "Mod 6 out", 0.0f, 100.0f, 100.0f },   // 191
    { "Mod 7 amt", -100.0f, 100.0f, 0.0f },   // 192
    { "Mod 7 out", 0.0f, 100.0f, 100.0f },   // 193
    { "Mod 8 amt", -100.0f, 100.0f, 0.0f },   // 194
    { "Mod 8 out", 0.0f, 100.0f, 100.0f },   // 195
    { "Mod 9 amt", -100.0f, 100.0f, 0.0f },   // 196
    { "Mod 9 out", 0.0f, 100.0f, 100.0f },   // 197
    { "Mod10 amt", -100.0f, 100.0f, 0.0f },   // 198
    { "Mod10 out", 0.0f, 100.0f, 100.0f },   // 199
    { "Mod11 amt", -100.0f, 100.0f, 0.0f },   // 200
    { "Mod11 out", 0.0f, 100.0f, 100.0f },   // 201
    { "Mod12 amt", -100.0f, 100.0f, 0.0f },   // 202
    { "Mod12 out", 0.0f, 100.0f, 100.0f },   // 203
    { "Mod13 amt", -100.0f, 100.0f, 0.0f },   // 204
    { "Mod13 out", 0.0f, 100.0f, 100.0f },   // 205
    { "Mod14 amt", -100.0f, 100.0f, 0.0f },   // 206
    { "Mod14 out", 0.0f, 100.0f, 100.0f },   // 207
    { "Mod15 amt", -100.0f, 100.0f, 0.0f },   // 208
    { "Mod15 out", 0.0f, 100.0f, 100.0f },   // 209
    { "Mod16 amt", -100.0f, 100.0f, 0.0f },   // 210
    { "Mod16 out", 0.0f, 100.0f, 100.0f },   // 211
    { "Osc A On", 0.0f, 1.0f, 1.0f },   // 212
    { "Osc B On", 0.0f, 1.0f, 0.0f },   // 213
    { "Osc N On", 0.0f, 1.0f, 0.0f },   // 214
    { "Osc S On", 0.0f, 1.0f, 0.0f },   // 215
    { "Filter On", 0.0f, 1.0f, 0.0f },   // 216
    { "Mod Wheel", 0.0f, 100.0f, 0.0f },   // 217
    { "Macro 1", 0.0f, 100.0f, 0.0f },   // 218
    { "Macro 2", 0.0f, 100.0f, 0.0f },   // 219
    { "Macro 3", 0.0f, 100.0f, 0.0f },   // 220
    { "Macro 4", 0.0f, 100.0f, 0.0f },   // 221
    { "Amp.", 0.0f, 0.0f, 0.0f },   // 222
    { "LFO1 smooth", 0.0f, 100.0f, 0.0f },   // 223
    { "LFO2 smooth", 0.0f, 100.0f, 0.0f },   // 224
    { "LFO3 smooth", 0.0f, 100.0f, 0.0f },   // 225
    { "LFO4 smooth", 0.0f, 100.0f, 0.0f },   // 226
    { "Pitch Bend", 0.0f, 1.0f, 0.5f },   // 227
    { "Mod17 amt", -100.0f, 100.0f, 0.0f },   // 228
    { "Mod17 out", 0.0f, 100.0f, 100.0f },   // 229
    { "Mod18 amt", -100.0f, 100.0f, 0.0f },   // 230
    { "Mod18 out", 0.0f, 100.0f, 100.0f },   // 231
    { "Mod19 amt", -100.0f, 100.0f, 0.0f },   // 232
    { "Mod19 out", 0.0f, 100.0f, 100.0f },   // 233
    { "Mod20 amt", -100.0f, 100.0f, 0.0f },   // 234
    { "Mod20 out", 0.0f, 100.0f, 100.0f },   // 235
    { "Mod21 amt", -100.0f, 100.0f, 0.0f },   // 236
    { "Mod21 out", 0.0f, 100.0f, 100.0f },   // 237
    { "Mod22 amt", -100.0f, 100.0f, 0.0f },   // 238
    { "Mod22 out", 0.0f, 100.0f, 100.0f },   // 239
    { "Mod23 amt", -100.0f, 100.0f, 0.0f },   // 240
    { "Mod23 out", 0.0f, 100.0f, 100.0f },   // 241
    { "Mod24 amt", -100.0f, 100.0f, 0.0f },   // 242
    { "Mod24 out", 0.0f, 100.0f, 100.0f },   // 243
    { "Mod25 amt", -100.0f, 100.0f, 0.0f },   // 244
    { "Mod25 out", 0.0f, 100.0f, 100.0f },   // 245
    { "Mod26 amt", -100.0f, 100.0f, 0.0f },   // 246
    { "Mod26 out", 0.0f, 100.0f, 100.0f },   // 247
    { "Mod27 amt", -100.0f, 100.0f, 0.0f },   // 248
    { "Mod27 out", 0.0f, 100.0f, 100.0f },   // 249
    { "Mod28 amt", -100.0f, 100.0f, 0.0f },   // 250
    { "Mod28 out", 0.0f, 100.0f, 100.0f },   // 251
    { "Mod29 amt", -100.0f, 100.0f, 0.0f },   // 252
    { "Mod29 out", 0.0f, 100.0f, 100.0f },   // 253
    { "Mod30 amt", -100.0f, 100.0f, 0.0f },   // 254
    { "Mod30 out", 0.0f, 100.0f, 100.0f },   // 255
    { "Mod31 amt", -100.0f, 100.0f, 0.0f },   // 256
    { "Mod31 out", 0.0f, 100.0f, 100.0f },   // 257
    { "Mod32 amt", -100.0f, 100.0f, 0.0f },   // 258
    { "Mod32 out", 0.0f, 100.0f, 100.0f },   // 259
    { "LFO5Rate", 0.0f, 1.0f, 0.5f },   // 260
    { "LFO6Rate", 0.0f, 1.0f, 0.5f },   // 261
    { "LFO7Rate", 0.0f, 1.0f, 0.5f },   // 262
    { "LFO8Rate", 0.0f, 1.0f, 0.5f },   // 263
    { "LFO5 smooth", 0.0f, 100.0f, 0.0f },   // 264
    { "LFO6 smooth", 0.0f, 100.0f, 0.0f },   // 265
    { "LFO7 smooth", 0.0f, 100.0f, 0.0f },   // 266
    { "LFO8 smooth", 0.0f, 100.0f, 0.0f },   // 267
    { "FXFil Pan", 0.0f, 100.0f, 50.0f },   // 268
    { "Comp_Wet", 0.0f, 100.0f, 50.0f },   // 269
    { "CompMB L", 0.0f, 200.0f, 100.0f },   // 270
    { "CompMB M", 0.0f, 200.0f, 100.0f },   // 271
    { "CompMB H", 0.0f, 200.0f, 100.0f },   // 272
    { "LFO1 Rise", 0.0f, 1.0f, 0.0f },   // 273
    { "LFO2 Rise", 0.0f, 1.0f, 0.0f },   // 274
    { "LFO3 Rise", 0.0f, 1.0f, 0.0f },   // 275
    { "LFO4 Rise", 0.0f, 1.0f, 0.0f },   // 276
    { "LFO5 Rise", 0.0f, 1.0f, 0.0f },   // 277
    { "LFO6 Rise", 0.0f, 1.0f, 0.0f },   // 278
    { "LFO7 Rise", 0.0f, 1.0f, 0.0f },   // 279
    { "LFO8 Rise", 0.0f, 1.0f, 0.0f },   // 280
    { "LFO1 Delay", 0.0f, 1.0f, 0.0f },   // 281
    { "LFO2 Delay", 0.0f, 1.0f, 0.0f },   // 282
    { "LFO3 Delay", 0.0f, 1.0f, 0.0f },   // 283
    { "LFO4 Delay", 0.0f, 1.0f, 0.0f },   // 284
    { "LFO5 Delay", 0.0f, 1.0f, 0.0f },   // 285
    { "LFO6 Delay", 0.0f, 1.0f, 0.0f },   // 286
    { "LFO7 Delay", 0.0f, 1.0f, 0.0f },   // 287
    { "LFO8 Delay", 0.0f, 1.0f, 0.0f },   // 288
    { "FX Dist Level", 0.0f, 1.0f, 0.5f },   // 289
    { "FX Flg Level", 0.0f, 1.0f, 0.5f },   // 290
    { "FX Phaser Level", 0.0f, 1.0f, 0.5f },   // 291
    { "FX Chorus Level", 0.0f, 1.0f, 0.5f },   // 292
    { "FX Delay Level", 0.0f, 1.0f, 0.5f },   // 293
    { "FX Comp Level", 0.0f, 1.0f, 0.5f },   // 294
    { "FX Reverb Level", 0.0f, 1.0f, 0.5f },   // 295
    { "FX DimExp Level", 0.0f, 1.0f, 0.5f },   // 296
    { "FX Filter Level", 0.0f, 1.0f, 0.5f },   // 297
    { "FX Hyper Level", 0.0f, 1.0f, 0.5f },   // 298
};
inline constexpr int numParams = 299;
static_assert (sizeof (params) / sizeof (params[0]) == numParams);
}
