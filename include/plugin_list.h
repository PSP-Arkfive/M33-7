#ifndef M33_PLUGIN_LIST_H
#define M33_PLUGIN_LIST_H

#define PLUGIN_LIST_MAX_SIZE 4096
#define PLUGIN_PATH_MAX 256

typedef struct {
	int path_start;
	int path_length;
	int state_start;
	int state_length;
	int enabled;
} PluginLine;

/* Returns 1 for an entry, 0 at EOF, or -1 for a malformed line. */
static int pluginListNext(const char *data, int size, int *offset, PluginLine *entry)
{
	while (*offset < size)
	{
		int start = *offset;
		int end = start;
		int p;

		while (end < size && data[end] != '\r' && data[end] != '\n')
			end++;
		*offset = end;
		while (*offset < size && (data[*offset] == '\r' || data[*offset] == '\n'))
			(*offset)++;

		p = start;
		while (p < end && (data[p] == ' ' || data[p] == '\t'))
			p++;
		if (p == end || data[p] == '#')
			continue;
		entry->path_start = p;
		while (p < end && data[p] != ' ' && data[p] != '\t')
		{
			if ((unsigned char)data[p] < 0x20)
				return -1;
			p++;
		}
		entry->path_length = p - entry->path_start;
		if (entry->path_length >= PLUGIN_PATH_MAX)
			return -1;
		while (p < end && (data[p] == ' ' || data[p] == '\t'))
			p++;
		entry->state_start = p;
		entry->state_length = 0;
		entry->enabled = 0;
		if (p == end || data[p] == '#')
			return 1;
		entry->state_length = 1;
		if ((data[p] != '0' && data[p] != '1') ||
		    (p + 1 < end && data[p + 1] != ' ' && data[p + 1] != '\t' && data[p + 1] != '#'))
			return -1;
		entry->enabled = data[p] == '1';
		return 1;
	}
	return 0;
}

#endif
