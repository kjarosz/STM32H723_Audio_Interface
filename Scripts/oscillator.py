import math

def crystal_g_m(crystal, target_freq):
    """
    """
    esr = crystal["esr"]
    f = target_freq * 1e6
    c0 = crystal["C0"] * 1e-12
    cL = crystal["CL"] * 1e-12

    omega = 2 * math.pi * f
    print(f"omega = 2 * pi * f = 2 * 3.1914 * {f} = {omega}")
    capacitance = c0 + cL
    print(f"capacitance = C0 + CL = {c0} + {cL} = {capacitance}")

    return 4 * esr * (omega ** 2) * (capacitance ** 2)

G_m_crit_max = 0.0015 # A / V or 1.5 mA / V
G_m = 0.025 # G_m_crit_max * 5

I_DD = 0.0005 # 0.5 mA interpolated from datasheet

target_mcu_freq = 22.1184

candidate_crystals = [
    {
        "model": "X3225221184MSB4SI",
        "esr": 50,
        "C0": 3,
        "CL": 20,
        "DL_max": 1
    },
    {
        "model": "TXM22.1184M0004322LBCDO00T",
        "esr": 30,
        "C0": 5,
        "CL": 20, 
        "DL_max": 0.1 # mW -> 100 uW
    }
]

for crystal in candidate_crystals:
    print(f"Crystal {crystal["model"]}")
    print("========================================")
    g_m_crystal = crystal_g_m(crystal, target_mcu_freq)
    print(f"g_m_crystal = {g_m_crystal}")
    sufficient = G_m_crit_max > g_m_crystal
    print(f"G_m_crit_max > g_m_crystal == {G_m_crit_max} > {g_m_crystal} == {sufficient}")

    CLn = 2 * (crystal["CL"] - 5)
    print(f"C_L1 = C_L2 = 2 * (CL - Cs) = 2 * ({crystal["CL"]} - 5) = {CLn}")

    current_max_rms = math.sqrt((crystal["DL_max"]*1e-3)/crystal["esr"])
    print(f"current_max_rms = {current_max_rms}")
    R_ext_needed = "needs Rext" if (I_DD > current_max_rms) else "no Rext needed"
    print(f"I_DD > current_max_rmx = {I_DD} > {current_max_rms} -> {R_ext_needed}")
    print("========================================")

