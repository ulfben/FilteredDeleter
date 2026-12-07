// FilteredDeleter deletes every file in the target folder whose name
// (ignoring the extension) does not exist in the source folder.

// It solves a niche problem for me, after photographing big events.
// I shoot JPG+RAW. RAW files are enormously slow to flip through.
// Thus, when I manually cull the set - throwing out all unusable photos -
// I only look at the JPGs. Leaving me with:
//    - a (source) folder of curated (JPG) files (<1000s of files, <10GB)
//    - a (target) folder with *all* (RAW) files (>1000s of files, >50GB)
// This program deletes all the unneeded RAW files.
//
// Usage: FilteredDeleter <source folder> <target folder> [--dry-run]

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;
using PathList = std::vector<fs::path>;
using StemSet = std::set<fs::path>;

PathList getFileList(const fs::path& dir); //returns a sorted list of the regular files in dir
StemSet getStems(const PathList& files);
PathList getUnmatched(const PathList& targetFiles, const StemSet& keep);
bool userConfirm(std::string_view message, std::string_view yes = "y");
std::size_t deleteFiles(const PathList& toRemove);
void printEach(const PathList& files);

int main(int argc, char* argv[]){
	const std::vector<std::string_view> args(argv + 1, argv + argc);
	const bool dryRun = std::ranges::find(args, "--dry-run") != args.end();
	PathList folders;
	for(const auto arg : args){
		if(arg != "--dry-run"){
			folders.emplace_back(arg);
		}
	}
	if(folders.size() != 2){
		std::cerr << "Usage: FilteredDeleter <source folder> <target folder> [--dry-run]\n"
			"Deletes every file in the target folder whose name (ignoring the extension)\n"
			"does not exist in the source folder.\n";
		return 2;
	}
	try{
		const PathList sourceFiles = getFileList(folders[0]);
		if(sourceFiles.empty()){ //would otherwise mean "delete everything in target"
			std::cerr << "Error: the source folder has no files. Refusing to continue.\n";
			return 1;
		}
		const PathList targetFiles = getFileList(folders[1]);
		const PathList toRemove = getUnmatched(targetFiles, getStems(sourceFiles));
		if(toRemove.empty()){
			std::cout << "Every file in the target has a match in the source. Nothing to delete.\n";
			return 0;
		}
		printEach(toRemove);
		std::cout << toRemove.size() << " of " << targetFiles.size()
			<< " files in the target have no match in the source.\n";
		if(dryRun){
			std::cout << "Dry run: nothing was deleted.\n";
			return 0;
		}
		if(!userConfirm("Press Y to delete these files.")){
			std::cout << "Nothing was deleted.\n";
			return 0;
		}
		const auto deleted = deleteFiles(toRemove);
		std::cout << "Deleted " << deleted << " of " << toRemove.size() << " files.\n";
		return deleted == toRemove.size() ? 0 : 1;
	} catch(const fs::filesystem_error& e){
		std::cerr << "Error: " << e.what() << '\n';
		return 1;
	}
}

PathList getFileList(const fs::path& dir){
	if(!fs::is_directory(dir)){
		throw fs::filesystem_error("cannot read folder", dir, std::make_error_code(std::errc::not_a_directory));
	}
	PathList out;
	for(const auto& entry : fs::directory_iterator(dir)){
		if(entry.is_regular_file()){
			out.push_back(entry.path());
		}
	}
	std::ranges::sort(out);
	return out;
}

StemSet getStems(const PathList& files){
	StemSet stems;
	std::ranges::transform(files, std::inserter(stems, stems.end()),
		[](const fs::path& file){ return file.stem(); }
	);
	return stems;
}

PathList getUnmatched(const PathList& targetFiles, const StemSet& keep){
	PathList toRemove;
	std::ranges::copy_if(targetFiles, std::back_inserter(toRemove),
		[&keep](const fs::path& file){ return !keep.contains(file.stem()); }
	);
	return toRemove;
}

void printEach(const PathList& files){
	for(const auto& file : files){
		std::cout << file.filename().string() << '\n';
	}
}

std::size_t deleteFiles(const PathList& toRemove){
	std::size_t deleted = 0;
	for(const auto& file : toRemove){
		std::error_code error;
		if(fs::remove(file, error)){
			++deleted;
		} else{
			std::cerr << "Error: unable to delete " << file.filename().string()
				<< ": " << error.message() << '\n';
		}
	}
	return deleted;
}

bool userConfirm(std::string_view message, std::string_view yes){
	std::cout << message << '\n';
	std::string response;
	std::getline(std::cin, response);
	std::ranges::transform(response, response.begin(),
		[](unsigned char c){ return static_cast<char>(std::tolower(c)); }
	);
	return response == yes;
}
