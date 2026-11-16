// CLI entry point for a JSON-based processor.

#include <chrono>
#include <filesystem>
#include <charconv>
#include <iostream>
#include <string>

#include <TROOT.h>

#include "ProcSetup.h"
#include "ProcessRun.h"


namespace {

void printUsage(const char* programName) {
	std::cout << "Usage: " << programName << " [-t n] <input.json>\n"
			  << "\n"
			  << "Provide a JSON file to start processing.\n"
			  << "Use -t n to process up to n bin files concurrently (default: 1).\n"
			  << "Use --help or -h to display this message.\n";
}

}  // namespace

int main(int argc, char* argv[]) {
	const std::string programName = (argc > 0 && argv[0] != nullptr) ? argv[0] : "biro_proc";

	if (argc < 2) {
		printUsage(programName.c_str());
		return 1;
	}

	std::size_t threadCount = 1;
	std::string inputFile;
	for (int argument = 1; argument < argc; argument++) {
		const std::string option(argv[argument]);
		if (option == "--help" || option == "-h") {
			printUsage(programName.c_str());
			return 0;
		}
		if (option == "-t") {
			if (argument + 1 >= argc) {
				std::cerr << "Error: -t requires a positive thread count.\n";
				return 1;
			}
			const std::string count(argv[++argument]);
			unsigned int parsedCount = 0;
			const auto result = std::from_chars(
				count.data(), count.data() + count.size(), parsedCount);
			if (result.ec != std::errc() || result.ptr != count.data() + count.size() ||
				parsedCount == 0) {
				std::cerr << "Error: thread count must be a positive integer.\n";
				return 1;
			}
			threadCount = parsedCount;
		} else if (inputFile.empty()) {
			inputFile = option;
		} else {
			std::cerr << "Error: unexpected argument: " << option << "\n";
			return 1;
		}
	}

	if (inputFile.empty()) {
		std::cerr << "Error: an input JSON file is required.\n";
		return 1;
	}

	const std::filesystem::path inputPath(inputFile);
	if (!std::filesystem::exists(inputPath)) {
		std::cerr << "Error: file not found: " << inputPath.string() << "\n";
		return 1;
	}

	if (inputPath.extension() != ".json") {
		std::cerr << "Error: expected a JSON file: " << inputPath.string() << "\n";
		return 1;
	}

#ifndef TUX_PROCESSING_MULTITHREADED
	if (threadCount > 1) {
		std::cerr << "Error: this build does not include multithreading; "
				  << "configure with -Dbuild_multithreaded=ON.\n";
		return 1;
	}
#endif

	std::cout << "Processing JSON file: " << inputPath.string() << "\n";
	const auto startTime = std::chrono::steady_clock::now();

#ifdef TUX_PROCESSING_MULTITHREADED
	if (threadCount > 1) {
		ROOT::EnableThreadSafety();
	}
#endif

	ProcSetup* procSetup = new ProcSetup(inputPath.string());
	procSetup->Print();

	int debug = 0;
	string run = procSetup->GetNextRun();
	while (!run.empty()) {
		debug = ProcessRun(procSetup, run, threadCount);
		if (debug != 0) {
			cerr << "Warning! ProcessRun exited with error code " << debug << endl;
		}
		run = procSetup->GetNextRun();
	}

	delete procSetup;

	const auto endTime = std::chrono::steady_clock::now();
	const double elapsedSeconds =
		std::chrono::duration<double>(endTime - startTime).count();
	std::cout << "Total processing time: " << elapsedSeconds << " seconds\n";

	return 0;
}
