#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Created on Wed Dec 23 12:23:16 2026

@author: thiago
"""

import numpy as np
import pandas as pd
import matplotlib.pyplot as plt

# ==============================================================================
# 1. LECTURA DEL CSV Y SEPARACIÓN DE REPOSO VS. GRILLA ACTIVA (M = 20)
# ==============================================================================
df = pd.read_csv("calibracion_emg.csv")

# Fila de cero (0 mVpp) para piso de ruido basal
cero = df[df["Amplitud_mVpp"] == 0].iloc[0]
print(f"Ruido basal (0 mVpp): RMS = {cero['RMS']:.2f} ± {cero['STD_RMS']:.2f} cuentas")

# Filtrar las 20 combinaciones activas (4 amplitudes x 5 frecuencias)
act = df[df["Amplitud_mVpp"] > 0].copy()

# Tensión diferencial eficaz real en entrada del AD620 (atenuador 10:1) [mVrms]
act["Vin_rms_real"] = (act["Amplitud_mVpp"] / 10.0) / (2.0 * np.sqrt(2.0))

# Conversión de cuentas RMS a tensión diferencial estimada (G_nom = 214, Vref = 3.3V)
G_nom = 214.0
S_nom = G_nom * (4095.0 / 3300.0)  # [cuentas / mVrms]

act["Vin_est"]     = act["RMS"] / S_nom
act["STD_Vin_est"] = act["STD_RMS"] / S_nom

# ==============================================================================
# 2. REGRESIÓN LINEAL Y FACTORES DE CORRECCIÓN (Sección IV-C)
# ==============================================================================
# Ajuste lineal: Cuentas_RMS = m * Vin_rms_real + b
m, b = np.polyfit(act["Vin_rms_real"], act["RMS"], 1)
r_sq = np.corrcoef(act["Vin_rms_real"], act["RMS"])[0, 1] ** 2

# Cocientes punto a punto en la grilla
act["ratio_T"] = act["Frecuencia_Hz"] / act["f_mediana_media"]
act["ratio_A"] = act["Vin_rms_real"] / act["Vin_est"]

alpha_T   = act["ratio_T"].mean()
u_alpha_T = act["ratio_T"].std(ddof=1)

alpha_A   = act["ratio_A"].mean()
u_alpha_A = act["ratio_A"].std(ddof=1)

print("\n--- RESULTADOS DE CALIBRACIÓN ---")
print(f"Recta de calibración: RMS = {m:.2f} * Vin_rms + ({b:.2f}) | R² = {r_sq:.5f}")
print(f"alpha_T = {alpha_T:.4f} ± {2*u_alpha_T:.4f} (k=2) | u(alpha_T) = {u_alpha_T:.4f}")
print(f"alpha_A = {alpha_A:.4f} ± {2*u_alpha_A:.4f} (k=2) | u(alpha_A) = {u_alpha_A:.4f}")

# ==============================================================================
# 3. CÁLCULO DE ERRORES PORCENTUALES ANTES Y DESPUÉS DE CALIBRAR
# ==============================================================================
# Sin calibrar
act["delta_f_antes"]  = ((act["f_mediana_media"] - act["Frecuencia_Hz"]) / act["Frecuencia_Hz"]) * 100.0
act["delta_A_antes"]  = ((act["Vin_est"] - act["Vin_rms_real"]) / act["Vin_rms_real"]) * 100.0
act["sigma_df_antes"] = (act["STD_f"] / act["Frecuencia_Hz"]) * 100.0
act["sigma_dA_antes"] = (act["STD_Vin_est"] / act["Vin_rms_real"]) * 100.0

# Post-calibración (aplicando alpha_T y alpha_A)
act["f_cal"]   = alpha_T * act["f_mediana_media"]
act["Vin_cal"] = alpha_A * act["Vin_est"]

act["delta_f_despues"]  = ((act["f_cal"] - act["Frecuencia_Hz"]) / act["Frecuencia_Hz"]) * 100.0
act["delta_A_despues"]  = ((act["Vin_cal"] - act["Vin_rms_real"]) / act["Vin_rms_real"]) * 100.0
act["sigma_df_despues"] = ((alpha_T * act["STD_f"]) / act["Frecuencia_Hz"]) * 100.0
act["sigma_dA_despues"] = ((alpha_A * act["STD_Vin_est"]) / act["Vin_rms_real"]) * 100.0

# ==============================================================================
# 4. FUNCIÓN PARA ARMAR MATRICES 4x5 Y GRAFICAR MAPAS DE CALOR
# ==============================================================================
def pivot_matriz(columna):
    tabla = act.pivot(index="Amplitud_mVpp", columns="Frecuencia_Hz", values=columna)
    return tabla.sort_index(ascending=True).sort_index(axis=1, ascending=True)

def graficar_grilla(sufijo, titulo_general, nombre_archivo):
    df_df = pivot_matriz(f"delta_f_{sufijo}")
    df_dA = pivot_matriz(f"delta_A_{sufijo}")
    df_sf = pivot_matriz(f"sigma_df_{sufijo}")
    df_sA = pivot_matriz(f"sigma_dA_{sufijo}")

    fig, axes = plt.subplots(2, 2, figsize=(11, 8.8), dpi=300)
    lim_err = np.ceil(max(np.abs(df_df.values).max(), np.abs(df_dA.values).max()))

    paneles = [
        (axes[0, 0], df_df, r"Error Frecuencia Mediana ($\delta_f$)", "RdBu_r", -lim_err, lim_err, "Error (%)"),
        (axes[0, 1], df_dA, r"Error Amplitud ($\delta_A$)",           "RdBu_r", -lim_err, lim_err, "Error (%)"),
        (axes[1, 0], df_sf, r"Desvío Estándar Error Frecuencia ($\sigma_{\delta f}$)", "Reds", 0, df_sf.values.max() * 1.05, "Desvío Estándar (%)"),
        (axes[1, 1], df_sA, r"Desvío Estándar Error Amplitud ($\sigma_{\delta A}$)",   "Reds", 0, df_sA.values.max() * 1.05, "Desvío Estándar (%)"),
    ]

    # Etiquetas de ejes: entrada diferencial en mVpp (2.5 a 10.0) y frecuencia en Hz
    y_labels = [f"{v / 10.0:.1f}" for v in df_df.index]
    x_labels = [f"{int(f)}" for f in df_df.columns]

    for ax, tabla, titulo, cmap, vmin, vmax, cbar_label in paneles:
        datos = tabla.values
        im = ax.imshow(datos, cmap=cmap, vmin=vmin, vmax=vmax, aspect="auto")
        ax.set_title(titulo, fontsize=11, pad=8)
        ax.set_xticks(np.arange(len(x_labels)))
        ax.set_yticks(np.arange(len(y_labels)))
        ax.set_xticklabels(x_labels, rotation=35, ha="right", fontsize=9)
        ax.set_yticklabels(y_labels, fontsize=9)
        ax.set_xlabel(r"Frecuencia ($f$) [Hz]", fontsize=9.5)
        ax.set_ylabel(r"Amplitud Diferencial ($V_{in}$) [$\mathrm{mV_{pp}}$]", fontsize=9.5)

        for i in range(datos.shape[0]):
            for j in range(datos.shape[1]):
                val = datos[i, j]
                norm = (val - vmin) / (vmax - vmin + 1e-12)
                color_txt = "white" if (cmap == "Reds" and norm > 0.65) or (cmap == "RdBu_r" and (norm > 0.82 or norm < 0.18)) else "#333333"
                ax.text(j, i, f"{val:.2f}", ha="center", va="center", color=color_txt, fontsize=8.5, fontweight="medium")

        cbar = fig.colorbar(im, ax=ax, fraction=0.046, pad=0.04)
        cbar.set_label(cbar_label, fontsize=8.5)
        cbar.ax.tick_params(labelsize=8)

    fig.suptitle(titulo_general, fontsize=13, fontweight="bold", y=0.98)
    plt.tight_layout(rect=[0, 0, 1, 0.95])
    plt.savefig(nombre_archivo, bbox_inches="tight")
    plt.show()

graficar_grilla("antes",   "Errores Relativos y Dispersión — Sin Calibrar",   "calibracion_antes.png")
graficar_grilla("despues", "Errores Relativos y Dispersión — Post-Calibración", "calibracion_despues.png")