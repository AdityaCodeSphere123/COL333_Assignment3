import sys
import matplotlib.pyplot as plt
import matplotlib.patches as patches
import random

def parse_city_file(filepath):
    """Parses the .city file to extract grid and path information."""
    try:
        with open(filepath, 'r') as f:
            lines = [line.strip() for line in f if line.strip()]
            
            scenario = int(lines[0])
            params = list(map(int, lines[1].split()))
            
            N, M, K, J = params[0], params[1], params[2], params[3]
            P = params[4] if scenario == 2 else 0
            
            starts = []
            ends = []
            for i in range(K):
                line_data = list(map(int, lines[2 + i].split()))
                starts.append((line_data[0], line_data[1]))
                ends.append((line_data[2], line_data[3]))
                
            popular_stations = []
            if scenario == 2 and P > 0:
                pop_line = list(map(int, lines[2 + K].split()))
                for i in range(P):
                    popular_stations.append((pop_line[2*i], pop_line[2*i+1]))

            return {
                "scenario": scenario, "N": N, "M": M, "K": K, "J": J, "P": P,
                "starts": starts, "ends": ends, "popular": popular_stations
            }
    except FileNotFoundError:
        print(f"❌ Error: City file not found at '{filepath}'")
        sys.exit(1)
    except (IOError, IndexError, ValueError) as e:
        print(f"❌ Error: Could not parse the city file. It may be malformed. Details: {e}")
        sys.exit(1)

def parse_metromap_file(filepath):
    """Parses the .metromap file to extract the path moves."""
    try:
        with open(filepath, 'r') as f:
            lines = [line.strip() for line in f if line.strip()]
            
            if len(lines) == 1 and lines[0] == '0':
                return "UNSAT"
                
            moves = []
            for line in lines:
                content = line.strip()
                # Robustly remove the trailing '0' and any preceding space
                if content.endswith(' 0'):
                    content = content[:-2]
                elif content.endswith('0'):
                    content = content[:-1]
                
                # Treat the result as a list of characters, ignoring any spaces
                moves.append(list(content.replace(" ", "")))
            return moves
    except FileNotFoundError:
        print(f"❌ Error: Metro map solution file not found at '{filepath}'")
        sys.exit(1)
    except (IOError, IndexError) as e:
        print(f"❌ Error: Could not parse the metromap file. Details: {e}")
        sys.exit(1)

def reconstruct_and_validate_paths(city_data, all_moves):
    """Reconstructs paths from moves and validates all constraints."""
    print("--- 🔍 Starting Validation ---")
    is_valid = True
    all_paths_coords = []
    
    if len(all_moves) != city_data['K']:
        print(f"❌ FAIL: Expected {city_data['K']} paths, but solution has {len(all_moves)}.")
        return None, False
    print("✅ PASS: Correct number of metro lines found.")
    
    grid_usage = {} 

    for k in range(city_data['K']):
        path_coords = []
        moves = all_moves[k]
        start_pos = city_data['starts'][k]
        end_pos = city_data['ends'][k]
        
        current_pos = list(start_pos)
        path_coords.append(tuple(current_pos))

        if tuple(current_pos) in grid_usage:
             print(f"❌ FAIL: Overlap on start point! Cell {tuple(current_pos)} is used by multiple paths.")
             is_valid = False
        grid_usage[tuple(current_pos)] = k

        turn_count = 0
        
        for i, move in enumerate(moves):
            last_move = moves[i-1] if i > 0 else None
            
            if move == 'R': current_pos[0] += 1
            elif move == 'L': current_pos[0] -= 1
            elif move == 'D': current_pos[1] += 1
            elif move == 'U': current_pos[1] -= 1
            else:
                print(f"❌ FAIL: Path {k} contains an invalid move character: '{move}'")
                is_valid = False
                break
            
            if last_move and move != last_move:
                turn_count += 1
            
            if tuple(current_pos) in grid_usage and grid_usage[tuple(current_pos)] != k:
                print(f"❌ FAIL: Path {k} overlaps with Path {grid_usage[tuple(current_pos)]} at cell {tuple(current_pos)}.")
                is_valid = False
            grid_usage[tuple(current_pos)] = k
            
            if not (0 <= current_pos[0] < city_data['N'] and 0 <= current_pos[1] < city_data['M']):
                print(f"❌ FAIL: Path {k} goes out of bounds at cell {tuple(current_pos)}.")
                is_valid = False
            
            path_coords.append(tuple(current_pos))

        if not is_valid: continue

        if tuple(current_pos) != end_pos:
            print(f"❌ FAIL: Path {k} ends at {tuple(current_pos)}, but should end at {end_pos}.")
            is_valid = False
        
        if turn_count > city_data['J']:
            print(f"❌ FAIL: Path {k} has {turn_count} turns, exceeding the limit of {city_data['J']}.")
            is_valid = False

        all_paths_coords.append(path_coords)

    if not is_valid: return all_paths_coords, False

    print("✅ PASS: All paths end at their correct destinations.")
    print(f"✅ PASS: All paths are within the turn limit of J={city_data['J']}.")
    print("✅ PASS: No paths go out of bounds.")
    print("✅ PASS: No paths overlap.")

    if city_data['scenario'] == 2 and city_data['P'] > 0:
        all_visited_cells = set(grid_usage.keys())
        unvisited_popular = [p for p in city_data['popular'] if p not in all_visited_cells]
        
        if unvisited_popular:
            print(f"❌ FAIL: The following popular stations were not visited: {unvisited_popular}")
        else:
            print("✅ PASS: All popular stations are visited.")
            
    return all_paths_coords, is_valid

def visualize_solution(city_data, all_paths_coords, filename):
    """Generates and displays a plot of the metro map."""
    N, M = city_data['N'], city_data['M']
    
    fig, ax = plt.subplots(figsize=(max(8, N * 0.5), max(8, M * 0.5)))
    ax.set_xticks(range(N))
    ax.set_yticks(range(M))
    ax.set_xlim(-0.5, N - 0.5)
    ax.set_ylim(-0.5, M - 0.5)
    ax.set_aspect('equal', adjustable='box')
    ax.grid(True, which='both', linestyle='--', linewidth=0.5)
    ax.set_title(f"Metro Map Solution for '{filename}'", fontsize=16)
    ax.set_xlabel("X-Coordinate")
    ax.set_ylabel("Y-Coordinate")
    
    ax.invert_yaxis()

    colors = [plt.cm.jet(i/max(1, city_data['K'])) for i in range(city_data['K'])]
    
    for k, path in enumerate(all_paths_coords):
        x_coords, y_coords = zip(*path)
        ax.plot(x_coords, y_coords, marker='.', linestyle='-', color=colors[k], linewidth=2.5, label=f'Path {k}')

    for k in range(city_data['K']):
        start = city_data['starts'][k]
        end = city_data['ends'][k]
        ax.plot(start[0], start[1], 'o', color=colors[k], markersize=12, markeredgecolor='black', label=f'Start {k}')
        ax.plot(end[0], end[1], 'X', color=colors[k], markersize=12, markeredgecolor='black', label=f'End {k}')

    if city_data.get('popular'):
        pop_x, pop_y = zip(*city_data['popular'])
        ax.plot(pop_x, pop_y, '*', color='gold', markersize=20, markeredgecolor='black', label='Popular')
        
    ax.legend()
    plt.tight_layout()
    
    output_filename = f"{filename}.png"
    plt.savefig(output_filename)
    print(f"\n✅ Visualization saved to '{output_filename}'")


def main():
    if len(sys.argv) != 2:
        print("Usage: python visualizer.py <problem_filename_without_extension>")
        sys.exit(1)
        
    base_filename = sys.argv[1]
    city_filepath = f"{base_filename}.city"
    metromap_filepath = f"{base_filename}.metromap"
    
    print(f"--- 🚇 Metro Map Validator & Visualizer ---")
    print(f"Loading problem from: {city_filepath}")
    print(f"Loading solution from: {metromap_filepath}\n")
    
    city_data = parse_city_file(city_filepath)
    all_moves = parse_metromap_file(metromap_filepath)
    
    if all_moves == "UNSAT":
        print("--- 📋 Result ---")
        print("Solution is UNSATISFIABLE. No map to display.")
        print("------------------")
        return

    all_paths_coords, is_valid = reconstruct_and_validate_paths(city_data, all_moves)
    
    print("\n--- 📋 Final Result ---")
    if is_valid:
        print("✅✅✅ Solution is VALID! ✅✅✅")
        visualize_solution(city_data, all_paths_coords, base_filename)
    else:
        print("❌❌❌ Solution is INVALID. ❌❌❌")
        print("No visualization will be generated for an invalid solution.")
        visualize_solution(city_data, all_paths_coords, base_filename)
    print("----------------------")


if __name__ == "__main__":
    main()
