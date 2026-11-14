extern int lto_archive_value(int value);
extern int native_archive_value(int value);
int lto_entry(int value)
{
    return lto_archive_value(value) + native_archive_value(value);
}
