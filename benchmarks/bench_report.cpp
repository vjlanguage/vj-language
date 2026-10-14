/**
 * @file bench_report.cpp
 * @brief Benchmark Report Generator
 * 
 * Generates comprehensive reports in multiple formats:
 * - Text summary
 * - HTML with charts
 * - Markdown for docs
 * - JSON for data processing
 * - CSV for spreadsheets
 */

extern "C" {
#include "vj/benchmark.hpp"
#include "vj/perf_tracker.hpp"
}


#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cmath>

// ============================================================================
// Report Configuration
// ============================================================================

typedef struct {
    const char* title;
    const char* output_dir;
    bool include_history;
    bool include_comparison;
    bool include_trends;
    size_t history_days;
    double regression_threshold;
} ReportConfig;

static ReportConfig default_report_config(void) {
    return (ReportConfig){
        .title = "VJ Language Benchmark Report",
        .output_dir = "benchmarks/results",
        .include_history = true,
        .include_comparison = true,
        .include_trends = true,
        .history_days = 30,
        .regression_threshold = 5.0,
    };
}

// ============================================================================
// Text Report
// ============================================================================

void generate_text_report(const VJBenchResult* results, size_t count, FILE* out) {
    fprintf(out, "╔══════════════════════════════════════════════════════════════════════════════╗\n");
    fprintf(out, "║                        VJ LANGUAGE BENCHMARK REPORT                         ║\n");
    fprintf(out, "╠══════════════════════════════════════════════════════════════════════════════╣\n");
    
    time_t now = time(nullptr);
    char time_str[64];
    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", localtime(&now));
    fprintf(out, "║  Generated: %-65s║\n", time_str);
    fprintf(out, "║  Benchmarks: %-64zu║\n", count);
    fprintf(out, "╠══════════════════════════════════════════════════════════════════════════════╣\n");
    fprintf(out, "║  %-40s │ %12s │ %12s │ %8s ║\n", "Benchmark", "Mean (ns)", "Stddev", "Ops/sec");
    fprintf(out, "╠══════════════════════════════════════════════════════════════════════════════╣\n");
    
    double total_time = 0;
    size_t improved = 0, regressed = 0;
    
    for (size_t i = 0; i < count; i++) {
        const VJBenchResult* r = &results[i];
        
        const char* status_icon = " ";
        if (r->status == VJ_BENCH_RESULT_IMPROVED) {
            status_icon = "↓";
            improved++;
        } else if (r->status == VJ_BENCH_RESULT_REGRESSED) {
            status_icon = "↑";
            regressed++;
        }
        
        fprintf(out, "║ %s%-39s │ %12.2f │ %12.2f │ %8.0f ║\n",
                status_icon, r->name, r->mean_time_ns, r->stddev_ns, r->ops_per_sec);
        
        total_time += r->mean_time_ns;
    }
    
    fprintf(out, "╠══════════════════════════════════════════════════════════════════════════════╣\n");
    fprintf(out, "║  Summary:                                                                   ║\n");
    fprintf(out, "║    Total mean time: %12.2f ms                                          ║\n", total_time / 1e6);
    fprintf(out, "║    Improved: %zu  Regressed: %zu  Unchanged: %zu                               ║\n",
            improved, regressed, count - improved - regressed);
    fprintf(out, "╚══════════════════════════════════════════════════════════════════════════════╝\n");
}

// ============================================================================
// HTML Report
// ============================================================================

void generate_html_report(const VJBenchResult* results, size_t count, 
                          const ReportConfig* config, const char* path) {
    FILE* f = fopen(path, "w");
    if (!f) return;
    
    fprintf(f, "<!DOCTYPE html>\n");
    fprintf(f, "<html lang=\"en\">\n");
    fprintf(f, "<head>\n");
    fprintf(f, "  <meta charset=\"UTF-8\">\n");
    fprintf(f, "  <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n");
    fprintf(f, "  <title>%s</title>\n", config->title);
    fprintf(f, "  <script src=\"https://cdn.jsdelivr.net/npm/chart.js\"></script>\n");
    fprintf(f, "  <style>\n");
    fprintf(f, "    :root {\n");
    fprintf(f, "      --bg-primary: #1a1a2e;\n");
    fprintf(f, "      --bg-secondary: #16213e;\n");
    fprintf(f, "      --text-primary: #eee;\n");
    fprintf(f, "      --text-secondary: #aaa;\n");
    fprintf(f, "      --accent: #0f3460;\n");
    fprintf(f, "      --success: #00b894;\n");
    fprintf(f, "      --warning: #fdcb6e;\n");
    fprintf(f, "      --danger: #d63031;\n");
    fprintf(f, "    }\n");
    fprintf(f, "    body {\n");
    fprintf(f, "      font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif;\n");
    fprintf(f, "      background: var(--bg-primary);\n");
    fprintf(f, "      color: var(--text-primary);\n");
    fprintf(f, "      margin: 0;\n");
    fprintf(f, "      padding: 20px;\n");
    fprintf(f, "    }\n");
    fprintf(f, "    .container { max-width: 1200px; margin: 0 auto; }\n");
    fprintf(f, "    h1 { text-align: center; margin-bottom: 30px; }\n");
    fprintf(f, "    .summary {\n");
    fprintf(f, "      display: grid;\n");
    fprintf(f, "      grid-template-columns: repeat(auto-fit, minmax(200px, 1fr));\n");
    fprintf(f, "      gap: 20px;\n");
    fprintf(f, "      margin-bottom: 30px;\n");
    fprintf(f, "    }\n");
    fprintf(f, "    .card {\n");
    fprintf(f, "      background: var(--bg-secondary);\n");
    fprintf(f, "      padding: 20px;\n");
    fprintf(f, "      border-radius: 10px;\n");
    fprintf(f, "      text-align: center;\n");
    fprintf(f, "    }\n");
    fprintf(f, "    .card-value { font-size: 2em; font-weight: bold; }\n");
    fprintf(f, "    .card-label { color: var(--text-secondary); }\n");
    fprintf(f, "    .improved { color: var(--success); }\n");
    fprintf(f, "    .regressed { color: var(--danger); }\n");
    fprintf(f, "    table {\n");
    fprintf(f, "      width: 100%%;\n");
    fprintf(f, "      border-collapse: collapse;\n");
    fprintf(f, "      background: var(--bg-secondary);\n");
    fprintf(f, "      border-radius: 10px;\n");
    fprintf(f, "      overflow: hidden;\n");
    fprintf(f, "    }\n");
    fprintf(f, "    th, td {\n");
    fprintf(f, "      padding: 12px 15px;\n");
    fprintf(f, "      text-align: left;\n");
    fprintf(f, "      border-bottom: 1px solid var(--accent);\n");
    fprintf(f, "    }\n");
    fprintf(f, "    th { background: var(--accent); }\n");
    fprintf(f, "    tr:hover { background: rgba(255,255,255,0.05); }\n");
    fprintf(f, "    .chart-container {\n");
    fprintf(f, "      background: var(--bg-secondary);\n");
    fprintf(f, "      padding: 20px;\n");
    fprintf(f, "      border-radius: 10px;\n");
    fprintf(f, "      margin: 30px 0;\n");
    fprintf(f, "    }\n");
    fprintf(f, "  </style>\n");
    fprintf(f, "</head>\n");
    fprintf(f, "<body>\n");
    fprintf(f, "  <div class=\"container\">\n");
    fprintf(f, "    <h1>%s</h1>\n", config->title);
    
    // Summary cards
    size_t improved = 0, regressed = 0;
    double total_time = 0;
    double fastest = 1e18, slowest = 0;
    
    for (size_t i = 0; i < count; i++) {
        if (results[i].status == VJ_BENCH_RESULT_IMPROVED) improved++;
        if (results[i].status == VJ_BENCH_RESULT_REGRESSED) regressed++;
        total_time += results[i].mean_time_ns;
        if (results[i].mean_time_ns < fastest) fastest = results[i].mean_time_ns;
        if (results[i].mean_time_ns > slowest) slowest = results[i].mean_time_ns;
    }
    
    fprintf(f, "    <div class=\"summary\">\n");
    fprintf(f, "      <div class=\"card\">\n");
    fprintf(f, "        <div class=\"card-value\">%zu</div>\n", count);
    fprintf(f, "        <div class=\"card-label\">Benchmarks</div>\n");
    fprintf(f, "      </div>\n");
    fprintf(f, "      <div class=\"card\">\n");
    fprintf(f, "        <div class=\"card-value improved\">%zu</div>\n", improved);
    fprintf(f, "        <div class=\"card-label\">Improved</div>\n");
    fprintf(f, "      </div>\n");
    fprintf(f, "      <div class=\"card\">\n");
    fprintf(f, "        <div class=\"card-value regressed\">%zu</div>\n", regressed);
    fprintf(f, "        <div class=\"card-label\">Regressed</div>\n");
    fprintf(f, "      </div>\n");
    fprintf(f, "      <div class=\"card\">\n");
    fprintf(f, "        <div class=\"card-value\">%.2f ms</div>\n", total_time / 1e6);
    fprintf(f, "        <div class=\"card-label\">Total Time</div>\n");
    fprintf(f, "      </div>\n");
    fprintf(f, "    </div>\n");
    
    // Chart
    fprintf(f, "    <div class=\"chart-container\">\n");
    fprintf(f, "      <canvas id=\"benchChart\"></canvas>\n");
    fprintf(f, "    </div>\n");
    
    // Results table
    fprintf(f, "    <h2>Detailed Results</h2>\n");
    fprintf(f, "    <table>\n");
    fprintf(f, "      <thead>\n");
    fprintf(f, "        <tr>\n");
    fprintf(f, "          <th>Benchmark</th>\n");
    fprintf(f, "          <th>Mean (ns)</th>\n");
    fprintf(f, "          <th>Std Dev</th>\n");
    fprintf(f, "          <th>Min</th>\n");
    fprintf(f, "          <th>Max</th>\n");
    fprintf(f, "          <th>Ops/sec</th>\n");
    fprintf(f, "          <th>Change</th>\n");
    fprintf(f, "        </tr>\n");
    fprintf(f, "      </thead>\n");
    fprintf(f, "      <tbody>\n");
    
    for (size_t i = 0; i < count; i++) {
        const VJBenchResult* r = &results[i];
        const char* css_class = "";
        if (r->status == VJ_BENCH_RESULT_IMPROVED) css_class = "improved";
        if (r->status == VJ_BENCH_RESULT_REGRESSED) css_class = "regressed";
        
        fprintf(f, "        <tr>\n");
        fprintf(f, "          <td>%s</td>\n", r->name);
        fprintf(f, "          <td>%.2f</td>\n", r->mean_time_ns);
        fprintf(f, "          <td>%.2f</td>\n", r->stddev_ns);
        fprintf(f, "          <td>%lu</td>\n", (unsigned long)r->min_time_ns);
        fprintf(f, "          <td>%lu</td>\n", (unsigned long)r->max_time_ns);
        fprintf(f, "          <td>%.0f</td>\n", r->ops_per_sec);
        fprintf(f, "          <td class=\"%s\">%+.1f%%</td>\n", 
                css_class, r->change_percent);
        fprintf(f, "        </tr>\n");
    }
    
    fprintf(f, "      </tbody>\n");
    fprintf(f, "    </table>\n");
    
    // Chart script
    fprintf(f, "    <script>\n");
    fprintf(f, "      const ctx = document.getElementById('benchChart').getContext('2d');\n");
    fprintf(f, "      new Chart(ctx, {\n");
    fprintf(f, "        type: 'bar',\n");
    fprintf(f, "        data: {\n");
    fprintf(f, "          labels: [");
    for (size_t i = 0; i < count; i++) {
        fprintf(f, "'%s'%s", results[i].name, i < count - 1 ? "," : "");
    }
    fprintf(f, "],\n");
    fprintf(f, "          datasets: [{\n");
    fprintf(f, "            label: 'Mean Time (ns)',\n");
    fprintf(f, "            data: [");
    for (size_t i = 0; i < count; i++) {
        fprintf(f, "%.2f%s", results[i].mean_time_ns, i < count - 1 ? "," : "");
    }
    fprintf(f, "],\n");
    fprintf(f, "            backgroundColor: [");
    for (size_t i = 0; i < count; i++) {
        const char* color = "'rgba(54, 162, 235, 0.8)'";
        if (results[i].status == VJ_BENCH_RESULT_IMPROVED) 
            color = "'rgba(0, 184, 148, 0.8)'";
        if (results[i].status == VJ_BENCH_RESULT_REGRESSED) 
            color = "'rgba(214, 48, 49, 0.8)'";
        fprintf(f, "%s%s", color, i < count - 1 ? "," : "");
    }
    fprintf(f, "]\n");
    fprintf(f, "          }]\n");
    fprintf(f, "        },\n");
    fprintf(f, "        options: {\n");
    fprintf(f, "          responsive: true,\n");
    fprintf(f, "          plugins: { legend: { labels: { color: '#eee' }}},\n");
    fprintf(f, "          scales: {\n");
    fprintf(f, "            x: { ticks: { color: '#aaa' }},\n");
    fprintf(f, "            y: { ticks: { color: '#aaa' }, title: { display: true, text: 'Time (ns)', color: '#eee' }}\n");
    fprintf(f, "          }\n");
    fprintf(f, "        }\n");
    fprintf(f, "      });\n");
    fprintf(f, "    </script>\n");
    
    // Footer
    time_t now = time(nullptr);
    char time_str[64];
    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", localtime(&now));
    fprintf(f, "    <p style=\"text-align: center; color: var(--text-secondary); margin-top: 30px;\">\n");
    fprintf(f, "      Generated: %s\n", time_str);
    fprintf(f, "    </p>\n");
    
    fprintf(f, "  </div>\n");
    fprintf(f, "</body>\n");
    fprintf(f, "</html>\n");
    
    fclose(f);
}

// ============================================================================
// Markdown Report
// ============================================================================

void generate_markdown_report(const VJBenchResult* results, size_t count,
                               const ReportConfig* config, const char* path) {
    FILE* f = fopen(path, "w");
    if (!f) return;
    
    time_t now = time(nullptr);
    char time_str[64];
    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", localtime(&now));
    
    fprintf(f, "# %s\n\n", config->title);
    fprintf(f, "Generated: %s\n\n", time_str);
    
    // Summary
    size_t improved = 0, regressed = 0;
    double total_time = 0;
    
    for (size_t i = 0; i < count; i++) {
        if (results[i].status == VJ_BENCH_RESULT_IMPROVED) improved++;
        if (results[i].status == VJ_BENCH_RESULT_REGRESSED) regressed++;
        total_time += results[i].mean_time_ns;
    }
    
    fprintf(f, "## Summary\n\n");
    fprintf(f, "| Metric | Value |\n");
    fprintf(f, "|--------|-------|\n");
    fprintf(f, "| Total Benchmarks | %zu |\n", count);
    fprintf(f, "| Improved | %zu |\n", improved);
    fprintf(f, "| Regressed | %zu |\n", regressed);
    fprintf(f, "| Total Time | %.2f ms |\n\n", total_time / 1e6);
    
    // Results
    fprintf(f, "## Results\n\n");
    fprintf(f, "| Benchmark | Mean (ns) | Std Dev | Min | Max | Ops/sec | Change |\n");
    fprintf(f, "|-----------|----------:|--------:|----:|----:|--------:|-------:|\n");
    
    for (size_t i = 0; i < count; i++) {
        const VJBenchResult* r = &results[i];
        const char* icon = "";
        if (r->status == VJ_BENCH_RESULT_IMPROVED) icon = "✅ ";
        if (r->status == VJ_BENCH_RESULT_REGRESSED) icon = "❌ ";
        
        fprintf(f, "| %s%s | %.2f | %.2f | %lu | %lu | %.0f | %+.1f%% |\n",
                icon, r->name, r->mean_time_ns, r->stddev_ns,
                (unsigned long)r->min_time_ns, (unsigned long)r->max_time_ns,
                r->ops_per_sec, r->change_percent);
    }
    
    // Legend
    fprintf(f, "\n### Legend\n\n");
    fprintf(f, "- ✅ Improved (>%.1f%% faster)\n", config->regression_threshold);
    fprintf(f, "- ❌ Regressed (>%.1f%% slower)\n", config->regression_threshold);
    fprintf(f, "- No icon = within threshold\n");
    
    fclose(f);
}

// ============================================================================
// JSON Report
// ============================================================================

void generate_json_report(const VJBenchResult* results, size_t count,
                           const ReportConfig* config, const char* path) {
    FILE* f = fopen(path, "w");
    if (!f) return;
    
    time_t now = time(nullptr);
    
    fprintf(f, "{\n");
    fprintf(f, "  \"title\": \"%s\",\n", config->title);
    fprintf(f, "  \"generated\": %ld,\n", (long)now);
    fprintf(f, "  \"count\": %zu,\n", count);
    fprintf(f, "  \"benchmarks\": [\n");
    
    for (size_t i = 0; i < count; i++) {
        const VJBenchResult* r = &results[i];
        
        fprintf(f, "    {\n");
        fprintf(f, "      \"name\": \"%s\",\n", r->name);
        fprintf(f, "      \"iterations\": %zu,\n", r->iterations);
        fprintf(f, "      \"mean_ns\": %.2f,\n", r->mean_time_ns);
        fprintf(f, "      \"stddev_ns\": %.2f,\n", r->stddev_ns);
        fprintf(f, "      \"min_ns\": %lu,\n", (unsigned long)r->min_time_ns);
        fprintf(f, "      \"max_ns\": %lu,\n", (unsigned long)r->max_time_ns);
        fprintf(f, "      \"median_ns\": %.2f,\n", r->median_ns);
        fprintf(f, "      \"p95_ns\": %.2f,\n", r->p95_ns);
        fprintf(f, "      \"p99_ns\": %.2f,\n", r->p99_ns);
        fprintf(f, "      \"ops_per_sec\": %.2f,\n", r->ops_per_sec);
        fprintf(f, "      \"bytes_processed\": %zu,\n", r->bytes_processed);
        fprintf(f, "      \"throughput_mbps\": %.2f,\n", r->throughput_mbps);
        fprintf(f, "      \"baseline_mean_ns\": %.2f,\n", r->baseline_mean_ns);
        fprintf(f, "      \"change_percent\": %.2f,\n", r->change_percent);
        fprintf(f, "      \"status\": \"%s\"\n",
                r->status == VJ_BENCH_RESULT_IMPROVED ? "improved" :
                r->status == VJ_BENCH_RESULT_REGRESSED ? "regressed" :
                r->status == VJ_BENCH_RESULT_NO_BASELINE ? "no_baseline" : "ok");
        fprintf(f, "    }%s\n", i < count - 1 ? "," : "");
    }
    
    fprintf(f, "  ]\n");
    fprintf(f, "}\n");
    
    fclose(f);
}

// ============================================================================
// CSV Report
// ============================================================================

void generate_csv_report(const VJBenchResult* results, size_t count,
                          const char* path) {
    FILE* f = fopen(path, "w");
    if (!f) return;
    
    fprintf(f, "name,iterations,mean_ns,stddev_ns,min_ns,max_ns,median_ns,");
    fprintf(f, "p95_ns,p99_ns,ops_per_sec,bytes,throughput_mbps,");
    fprintf(f, "baseline_ns,change_pct,status\n");
    
    for (size_t i = 0; i < count; i++) {
        const VJBenchResult* r = &results[i];
        
        fprintf(f, "%s,%zu,%.2f,%.2f,%lu,%lu,%.2f,%.2f,%.2f,%.2f,%zu,%.2f,%.2f,%.2f,%s\n",
                r->name, r->iterations, r->mean_time_ns, r->stddev_ns,
                (unsigned long)r->min_time_ns, (unsigned long)r->max_time_ns,
                r->median_ns, r->p95_ns, r->p99_ns, r->ops_per_sec,
                r->bytes_processed, r->throughput_mbps,
                r->baseline_mean_ns, r->change_percent,
                r->status == VJ_BENCH_RESULT_IMPROVED ? "improved" :
                r->status == VJ_BENCH_RESULT_REGRESSED ? "regressed" :
                r->status == VJ_BENCH_RESULT_NO_BASELINE ? "no_baseline" : "ok");
    }
    
    fclose(f);
}

// ============================================================================
// Main Report Generator
// ============================================================================

int generate_all_reports(const VJBenchResult* results, size_t count,
                          const ReportConfig* config) {
    char path[512];
    
    time_t now = time(nullptr);
    char timestamp[32];
    strftime(timestamp, sizeof(timestamp), "%Y%m%d_%H%M%S", localtime(&now));
    
    // Text to stdout
    generate_text_report(results, count, stdout);
    
    // HTML
    snprintf(path, sizeof(path), "%s/report_%s.html", config->output_dir, timestamp);
    generate_html_report(results, count, config, path);
    printf("Generated HTML report: %s\n", path);
    
    // Also generate latest.html
    snprintf(path, sizeof(path), "%s/latest.html", config->output_dir);
    generate_html_report(results, count, config, path);
    
    // Markdown
    snprintf(path, sizeof(path), "%s/report_%s.md", config->output_dir, timestamp);
    generate_markdown_report(results, count, config, path);
    printf("Generated Markdown report: %s\n", path);
    
    // JSON
    snprintf(path, sizeof(path), "%s/report_%s.json", config->output_dir, timestamp);
    generate_json_report(results, count, config, path);
    printf("Generated JSON report: %s\n", path);
    
    // CSV
    snprintf(path, sizeof(path), "%s/report_%s.csv", config->output_dir, timestamp);
    generate_csv_report(results, count, path);
    printf("Generated CSV report: %s\n", path);
    
    return 0;
}
