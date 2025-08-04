#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <sstream>
#include <algorithm>
#include <cctype>

// Trims whitespace from both ends of a string.
std::string trim(const std::string& s) {
    size_t first = s.find_first_not_of(" \t\n\r");
    if (std::string::npos == first) return "";
    size_t last = s.find_last_not_of(" \t\n\r");
    return s.substr(first, (last - first + 1));
}

// Parses a string value that may contain a metric suffix or be in scientific notation.
double parseValue(const std::string& str_val) {
    if (str_val.empty()) return 0.0;
    size_t chars_processed = 0;
    double numeric_val = 0.0;
    try {
        numeric_val = std::stod(str_val, &chars_processed);
    } catch (const std::invalid_argument& ia) {
        return 0.0;
    }
    if (chars_processed == str_val.length()) return numeric_val;
    std::string unit_part_str = str_val.substr(chars_processed);
    if (unit_part_str == "a") return numeric_val * 1e-18;
    if (unit_part_str == "f") return numeric_val * 1e-15;
    if (unit_part_str == "p") return numeric_val * 1e-12;
    if (unit_part_str == "n") return numeric_val * 1e-9;
    if (unit_part_str == "u") return numeric_val * 1e-6;
    if (unit_part_str == "m") return numeric_val * 1e-3;
    if (unit_part_str == "k") return numeric_val * 1e3;
    if (unit_part_str == "Meg" || unit_part_str == "meg") return numeric_val * 1e6;
    if (unit_part_str == "G") return numeric_val * 1e9;
    if (unit_part_str == "T") return numeric_val * 1e12;
    return numeric_val;
}

// Parses a line into columns using the determined start positions.
std::vector<std::string> parseLineByStarts(const std::string& line, const std::vector<size_t>& starts) {
    std::vector<std::string> columns;
    if (starts.empty()) return columns;
    for (size_t i = 0; i < starts.size(); ++i) {
        size_t start_pos = starts[i];
        size_t end_pos = (i + 1 < starts.size()) ? starts[i+1] : line.length();
        columns.push_back(trim(line.substr(start_pos, end_pos - start_pos)));
    }
    return columns;
}

int main(int argc, char* argv[]) {
    if (argc == 2 && std::string(argv[1]) == "--version") {
        std::cout << "Eishin 1.0 by Mossy_Pebble" << std::endl;
        return 0;
    }

    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <input_lis_file> <output_csv_file>" << std::endl;
        return 1;
    }

    std::string input_filename = argv[1];
    std::string output_filename = argv[2];

    std::ifstream infile(input_filename);
    if (!infile.is_open()) {
        std::cerr << "Error: Could not open input file " << input_filename << std::endl;
        return 1;
    }

    std::cout << "Parsing file: " << input_filename << std::endl;

    std::vector<std::vector<std::string>> all_final_headers;
    std::vector<std::vector<std::vector<double>>> all_data_blocks;
    std::string line;

    while (std::getline(infile, line)) {
        if (trim(line) == "x") {
            std::string header_line_1, header_line_2;
            std::vector<std::string> data_lines;
            std::vector<std::string> block_for_gutter_detection;

            // Find the two header lines
            while (std::getline(infile, line) && trim(line).empty());
            header_line_1 = line;
            block_for_gutter_detection.push_back(header_line_1);

            while (std::getline(infile, line) && trim(line).empty());
            header_line_2 = line;
            block_for_gutter_detection.push_back(header_line_2);

            // Read the rest of the block
            while (std::getline(infile, line) && trim(line) != "y") {
                data_lines.push_back(line);
                block_for_gutter_detection.push_back(line);
            }

            if (block_for_gutter_detection.empty()) continue;

            // Gutter detection
            size_t max_width = 0;
            for(const auto& l : block_for_gutter_detection) {
                if (l.length() > max_width) max_width = l.length();
            }

            std::vector<bool> is_gutter(max_width, true);
            for (const auto& l : block_for_gutter_detection) {
                for (size_t i = 0; i < l.length(); ++i) {
                    if (!std::isspace(l[i])) is_gutter[i] = false;
                }
            }

            std::vector<size_t> column_starts;
            bool in_gutter = true;
            for (size_t i = 0; i < max_width; ++i) {
                if (in_gutter && !is_gutter[i]) {
                    column_starts.push_back(i);
                    in_gutter = false;
                } else if (!in_gutter && is_gutter[i]) {
                    in_gutter = true;
                }
            }

            if (column_starts.empty()) continue;

            // Combine headers
            std::vector<std::string> parsed_h1 = parseLineByStarts(header_line_1, column_starts);
            std::vector<std::string> parsed_h2 = parseLineByStarts(header_line_2, column_starts);
            std::vector<std::string> final_headers(column_starts.size());

            for (size_t i = 0; i < final_headers.size(); ++i) {
                std::string h1_part = (i < parsed_h1.size()) ? parsed_h1[i] : "";
                std::string h2_part = (i < parsed_h2.size()) ? parsed_h2[i] : "";
                final_headers[i] = trim(h1_part + " " + h2_part);
            }
            all_final_headers.push_back(final_headers);

            // Parse data
            std::vector<std::vector<double>> current_data_rows;
            for (const auto& d_line : data_lines) {
                if (trim(d_line).empty()) continue;
                std::vector<std::string> parsed_cols = parseLineByStarts(d_line, column_starts);
                if (parsed_cols.size() == column_starts.size()) {
                    std::vector<double> row;
                    for (const auto& val_str : parsed_cols) {
                        row.push_back(parseValue(val_str));
                    }
                    current_data_rows.push_back(row);
                }
            }
            all_data_blocks.push_back(current_data_rows);
        }
    }
    infile.close();

    if (all_final_headers.empty()) {
        std::cerr << "Error: No valid data blocks found in the input file." << std::endl;
        return 1;
    }

    std::ofstream outfile(output_filename);
    if (!outfile.is_open()) {
        std::cerr << "Error: Could not open output file " << output_filename << std::endl;
        return 1;
    }

    std::cout << "Writing merged CSV to: " << output_filename << std::endl;

    for (size_t i = 0; i < all_final_headers.size(); ++i) {
        for (size_t j = 0; j < all_final_headers[i].size(); ++j) {
            outfile << all_final_headers[i][j] << ((i == all_final_headers.size() - 1 && j == all_final_headers[i].size() - 1) ? "" : ",");
        }
    }
    outfile << "\n";

    size_t max_rows = 0;
    for (const auto& block : all_data_blocks) {
        max_rows = std::max(max_rows, block.size());
    }

    for (size_t i = 0; i < max_rows; ++i) {
        for (size_t j = 0; j < all_data_blocks.size(); ++j) {
            if (i < all_data_blocks[j].size()) {
                for (size_t k = 0; k < all_data_blocks[j][i].size(); ++k) {
                    outfile << all_data_blocks[j][i][k] << ((j == all_data_blocks.size() - 1 && k == all_data_blocks[j][i].size() - 1) ? "" : ",");
                }
            } else {
                for (size_t k = 0; k < all_final_headers[j].size(); ++k) {
                    outfile << ((j == all_final_headers.size() - 1 && k == all_final_headers[j].size() - 1) ? "" : ",");
                }
            }
        }
        outfile << "\n";
    }
    outfile.close();

    std::cout << "Conversion complete." << std::endl;
    return 0;
}