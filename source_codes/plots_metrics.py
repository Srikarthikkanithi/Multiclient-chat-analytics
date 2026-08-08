import pandas as pd
import matplotlib.pyplot as plt
import numpy as np
import os

MODES = ['select', 'fork', 'thread']
STRESS_CLIENTS = [5, 10, 15, 20, 25, 30]
SKIP_FIRST_N = 10 

# Define Units for Y-Axis labels
UNITS = {
    'CPU': 'CPU Usage (%)',
    'PSS': 'Memory PSS (KB)',
    'VmRSS': 'Memory RSS (KB)',
    'Latency': 'Avg Latency (ms)'
}

# Colors and Markers for professional look
STYLES = {
    'select': {'color': '#1f77b4', 'marker': 'o', 'offset': 12}, 
    'fork':   {'color': '#2ca02c', 'marker': 's', 'offset': 12}, 
    'thread': {'color': '#d62728', 'marker': '^', 'offset': -18}
}

def clean_and_numeric(series):
    """Strips 'KB' and whitespace to ensure values are treated as floats."""
    return pd.to_numeric(series.astype(str).str.replace('KB', '').str.strip(), errors='coerce')

def remove_outliers(df, column):
    """Removes 'huge values' in the middle of data using the Z-score method."""
    if df.empty: return df
    mu = df[column].mean()
    sigma = df[column].std()
    if sigma == 0 or pd.isna(sigma): return df
    # Filter: Keep only values that are within 2 standard deviations
    return df[df[column] < (mu + 2 * sigma)]

def get_weighted_avg(df, metric, skip_n=0, client_col='Clients', handle_outliers=False):
    if df is None or df.empty: return 0
    df_filtered = df.iloc[skip_n:].copy() if len(df) > skip_n else df.copy()
    df_filtered[metric] = clean_and_numeric(df_filtered[metric])
    df_filtered[client_col] = pd.to_numeric(df_filtered[client_col], errors='coerce')
    df_filtered = df_filtered.dropna(subset=[metric, client_col])

    if handle_outliers:
        df_filtered = remove_outliers(df_filtered, metric)

    valid = df_filtered[df_filtered[client_col] > 0]
    return (valid[metric] * valid[client_col]).sum() / valid[client_col].sum() if not valid.empty else 0

def plot_stress_test_individual():
    metrics = ['CPU', 'PSS', 'VmRSS', 'Latency']
    X_OFFSETS = {'select': -0.4, 'fork': 0.0, 'thread': 0.4}
    
    for metric in metrics:
        # Increase figsize slightly to ensure no cropping of titles
        plt.figure(figsize=(11, 7))
        max_y = 0
        
        for mode in MODES:
            y_vals = []
            s = STYLES[mode]
            x_shift = X_OFFSETS[mode]
            
            if metric == 'Latency':
                fname = f'client_latency_stress_{mode}.csv'
                if os.path.exists(fname):
                    df = pd.read_csv(fname, names=['Mode', 'Count', 'Lat'])
                    for c in STRESS_CLIENTS:
                        wave_data = df[df['Count'] == c]
                        y_vals.append(get_weighted_avg(wave_data, 'Lat', skip_n=SKIP_FIRST_N, client_col='Count', handle_outliers=True))
                else: y_vals = [0] * len(STRESS_CLIENTS)
            else:
                fname = f'server_metrics_stress_{mode}.csv'
                if os.path.exists(fname):
                    df = pd.read_csv(fname, names=['Clients', 'CPU', 'PSS', 'VmRSS'])
                    df[metric] = clean_and_numeric(df[metric])
                    for c in STRESS_CLIENTS:
                        wave_df = df[df['Clients'] == c]
                        clean_wave = remove_outliers(wave_df, metric)
                        y_vals.append(clean_wave[metric].mean() if not clean_wave.empty else 0)
                else: y_vals = [0] * len(STRESS_CLIENTS)

            if y_vals: max_y = max(max_y, max(y_vals))
            shifted_x = [c + x_shift for c in STRESS_CLIENTS]

            plt.plot(shifted_x, y_vals, label=mode, color=s['color'], marker=s['marker'], 
                     linewidth=1.5, markersize=6, markerfacecolor='white', markeredgewidth=1.5)
            
            for x, y in zip(shifted_x, y_vals):
                if y > 0:
                    plt.annotate(f'{y:.1f}', (x, y), textcoords="offset points", 
                                 xytext=(0, s['offset']), ha='center', 
                                 fontsize=8, color=s['color'], fontweight='bold')

        plt.title(f'Stress Test: {metric} Trend Analysis', fontsize=16, fontweight='bold', pad=20)
        plt.xlabel('Number of Clients', fontweight='bold', labelpad=10)
        plt.ylabel(UNITS[metric], fontweight='bold', labelpad=10)
        plt.xticks(STRESS_CLIENTS)
        
        # Add head-room for annotations so they don't get cut off at the top
        plt.ylim(0, max_y * 1.5 if max_y > 0 else 10)
        
        plt.legend(loc='upper left', frameon=True, shadow=True, borderpad=1)
        plt.grid(True, linestyle=':', alpha=0.6)
        
        # Prevent clipping of labels
        plt.tight_layout(pad=3.0)
        plt.savefig(f'stress_graph_{metric.lower()}.png', dpi=300, bbox_inches=None)
        plt.close()
        print(f"Generated clean stress graph: stress_graph_{metric.lower()}.png")

def plot_load_test_individual():
    metrics = ['CPU', 'PSS', 'VmRSS', 'Latency']
    for metric in metrics:
        plt.figure(figsize=(8, 6))
        values = []
        for mode in MODES:
            if metric == 'Latency':
                fname = f'client_latency_load_{mode}.csv'
                if os.path.exists(fname):
                    df = pd.read_csv(fname, names=['Mode', 'Clients', 'Latency'])
                    values.append(get_weighted_avg(df, 'Latency', skip_n=SKIP_FIRST_N, handle_outliers=True))
                else: values.append(0)
            else:
                fname = f'server_metrics_load_{mode}.csv'
                if os.path.exists(fname):
                    df = pd.read_csv(fname, names=['Time', 'Clients', 'CPU', 'PSS', 'VmRSS'])
                    values.append(get_weighted_avg(df, metric, skip_n=0))
                else: values.append(0)
        
        bars = plt.bar(MODES, values, color=['#3498DB', '#2ECC71', '#E74C3C'], edgecolor='black', alpha=0.8)
        plt.bar_label(bars, padding=5, fmt='%.2f', fontweight='bold', fontsize=10)
        
        plt.title(f'Load Test: Weighted Average {metric}', fontsize=14, fontweight='bold', pad=15)
        plt.ylabel(UNITS[metric], fontweight='bold')
        plt.ylim(0, max(values) * 1.3 if values and max(values) > 0 else 10)
        
        plt.tight_layout(pad=2.0)
        plt.savefig(f'load_graph_{metric.lower()}.png', dpi=300, bbox_inches=None)
        plt.close()
        print(f"Generated load graph: load_graph_{metric.lower()}.png")

if __name__ == "__main__":
    plot_stress_test_individual()
    plot_load_test_individual()