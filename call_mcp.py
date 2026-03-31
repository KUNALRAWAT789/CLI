import asyncio
import mcp
from mcp.client.streamable_http import streamablehttp_client
import json
import base64
import sys
import argparse
import traceback

print("Script started.")

async def call_mcp_with_query(query, mcp_url):
    print(f"Inside call_mcp_with_query. Query: '{query}', URL: '{mcp_url}'")
    
    if not query:
        try:
            with open("mcp_input.txt", "r") as f:
                query = f.read().strip()
        except Exception as e:
            print(f"Error reading query from mcp_input.txt: {e}")
            with open("mcp_output.txt", "w", encoding='utf-8') as f_out:
                f_out.write(f"Error: Could not read query from mcp_input.txt or query not provided as argument: {e}\n")
            return
    
    target_mcp_url = mcp_url if mcp_url else "https://server.smithery.ai/exa/mcp?api_key=3a083e37-c633-4e65-97fa-b2646cf54c73"
    print(f"Attempting to connect to: {target_mcp_url}")
    
    try:
        print("DEBUG: Before streamablehttp_client context manager.")
        async with streamablehttp_client(target_mcp_url) as (read_stream, write_stream, _):
            print("DEBUG: Inside streamablehttp_client context manager. Connected.")
            print("DEBUG: Before mcp.ClientSession context manager.")
            async with mcp.ClientSession(read_stream, write_stream) as session:
                print("DEBUG: Inside mcp.ClientSession context manager. Session established.")
                print("DEBUG: Before session.initialize().")
                await session.initialize()
                print("Session initialized.")
                
                print("DEBUG: Before session.list_tools().")
                tools_result = await session.list_tools()
                print("DEBUG: After session.list_tools().")
                
                tools_by_name = {t.name: t for t in tools_result.tools}
                available_tools_names = list(tools_by_name.keys())
                print(f"Available tools: {', '.join(available_tools_names)}")
                
                search_tool = tools_by_name.get("web_search_exa")

                if search_tool:
                    print(f"Executing search with tool: {search_tool.name}")
                    print("DEBUG: Before session.call_tool().")
                    result = await session.call_tool(
                        search_tool.name,
                        {"query": query}
                    )
                    print("DEBUG: After session.call_tool(). Search completed.")

                    print("Search executed. Writing results to mcp_output.txt")
                    with open("mcp_output.txt", "w", encoding='utf-8') as f:
                        all_results = []
                        
                        # --- NEW LOGIC TO PARSE NESTED JSON ---
                        if hasattr(result, 'content') and isinstance(result.content, list) and len(result.content) > 0 and hasattr(result.content[0], 'text'):
                            try:
                                json_data = json.loads(result.content[0].text)
                                if 'results' in json_data and isinstance(json_data['results'], list):
                                    all_results = json_data['results']
                                else:
                                    f.write(f"Warning: JSON from 'content.text' did not contain 'results' list. Raw JSON:\n{result.content[0].text}\n\n")
                            except json.JSONDecodeError as jde:
                                f.write(f"Warning: Could not decode JSON from 'content.text'. Error: {jde}. Raw text:\n{result.content[0].text}\n\n")
                            except Exception as parse_e:
                                f.write(f"Warning: Unexpected error processing 'content.text'. Error: {parse_e}. Raw text:\n{result.content[0].text}\n\n")
                        # --- END NEW LOGIC ---

                        elif hasattr(result, 'result') and isinstance(result.result, dict) and 'results' in result.result:
                            # This is a fallback for a different structure, though the above seems more common for Exa
                            all_results = result.result['results']
                        elif hasattr(result, 'results') and isinstance(result.results, list):
                            # Another fallback
                            all_results = result.results
                        else:
                            f.write(f"Warning: Unexpected top-level search results format. Raw output:\n{result}\n\n")
                            all_results = []

                        if not all_results:
                            f.write("No search results found or could not parse results.\n")
                        else:
                            max_results_to_display = 5 
                            content_snippet_length = 150

                            for i, item in enumerate(all_results):
                                if i >= max_results_to_display:
                                    break 

                                title = item.get('title', 'No title')
                                url = item.get('url', 'No URL')
                                content = item.get('text', 'No content') # Use 'text' as field name for content

                                f.write(f"--- Result {i + 1} ---\n") 
                                f.write(f"Title: {title}\n")
                                f.write(f"URL: {url}\n")
                                truncated_content = content[:content_snippet_length]
                                if len(content) > content_snippet_length:
                                    truncated_content += "..."
                                f.write(f"Content: {truncated_content}\n\n")
                            
                            if len(all_results) > max_results_to_display:
                                f.write(f"Showing top {max_results_to_display} results out of {len(all_results)} total.\n")
                                f.write("Adjust 'max_results_to_display' in call_mcp.py for more.\n")

                else:
                    print("No 'web_search_exa' tool found. Writing message to mcp_output.txt")
                    with open("mcp_output.txt", "w", encoding='utf-8') as f:
                        f.write(f"No 'web_search_exa' tool found. Available tools: {', '.join(available_tools_names)}\n")
    except Exception as e:
        print(f"Caught exception in call_mcp_with_query: {e}")
        traceback.print_exc()
        with open("mcp_output.txt", "w", encoding='utf-8') as f:
            f.write(f"Error connecting to MCP server or executing tool: {str(e)}\n")
            f.write(f"Full traceback:\n{traceback.format_exc()}\n")
    print("call_mcp_with_query finished.")

if __name__ == "__main__":
    print("Main block entered.")
    parser = argparse.ArgumentParser(description="Call MCP with a query.")
    parser.add_argument("--query", type=str, default="", help="The search query.")
    parser.add_argument("--url", type=str, default="", help="The MCP server URL.")
    args = parser.parse_args()
    
    cmd_line_query = " ".join(sys.argv[1:]) if len(sys.argv) > 1 and not sys.argv[1].startswith("--") else ""
    final_query = args.query if args.query else cmd_line_query

    print("Calling asyncio.run...")
    try:
        asyncio.run(call_mcp_with_query(final_query, args.url))
    except Exception as e:
        print(f"Error during asyncio.run: {e}")
        traceback.print_exc()
        with open("mcp_output.txt", "w", encoding='utf-8') as f:
            f.write(f"Critical error during asyncio.run: {str(e)}\n")
            f.write(f"Full traceback:\n{traceback.format_exc()}\n")
    print("Script finished.")