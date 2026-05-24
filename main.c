#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <ctype.h>

#ifdef _WIN32
    #include <direct.h>   // Windows için klasör oluşturma kütüphanesi
#else
    #include <unistd.h>   // Linux için standart kütüphane
#endif

#define MAX_FILES 32
#define MAX_TOTAL_SIZE (200 * 1024 * 1024) // 200 MB Sınırı


int is_ascii_file(const char *filename) {
    FILE *f = fopen(filename, "r");
    if (!f) return 0;

    int c;
    while ((c = fgetc(f)) != EOF) {
        if (!isascii(c)) {
            fclose(f);
            return 0; 
        }
    }
    fclose(f);
    return 1; 
}


long get_file_size(const char *filename) {
    struct stat st;
    if (stat(filename, &st) == 0) {
        return st.st_size;
    }
    return -1;
}

// Girdi dosyalarını tek bir arşiv dosyasında birleştirme (-b modu)
void create_archive(int file_count, char *files[], const char *output_name) {
    long total_size = 0;

    
    for (int i = 0; i < file_count; i++) {
        if (!is_ascii_file(files[i])) {
            printf("Hata: '%s' bir ASCII dosyası değil!\n", files[i]);
            exit(1);
        }
        long sz = get_file_size(files[i]);
        if (sz < 0) {
            printf("Hata: '%s' dosyası okunamadı!\n", files[i]);
            exit(1);
        }
        total_size += sz;
    }

    // 200 MB boyut kontrolü
    if (total_size > MAX_TOTAL_SIZE) {
        printf("Hata: Toplam dosya boyutu 200 MB sınırını aşıyor!\n");
        exit(1);
    }

    FILE *out = fopen(output_name, "w");
    if (!out) {
        printf("Hata: Çıktı dosyası oluşturulamadı!\n");
        exit(1);
    }

    // Üstbilgi (Header) Yapısının Hazırlanması
    char header[4096] = "";
    for (int i = 0; i < file_count; i++) {
        struct stat st;
        stat(files[i], &st);
      
        unsigned int mode = st.st_mode & 0777; // Erişim izinlerini maskeleme
        
        char entry[256];
        sprintf(entry, "|%s,%o,%ld|", files[i], mode, (long)st.st_size);
        strcat(header, entry);
    }

    // Sabit 10 karakter uzunluğunda header boyutunun yazılması
    long header_len = strlen(header);
    fprintf(out, "%010ld", header_len); // Soluna 0 basarak 10 byte'a tamamlar
    fprintf(out, "%s", header);

    
    for (int i = 0; i < file_count; i++) {
        FILE *in = fopen(files[i], "r");
        if (in) {
            int c;
            while ((c = fgetc(in)) != EOF) {
                fputc(c, out);
            }
            fclose(in);
        }
    }

    fclose(out);
    printf("Dosyalar birleştirildi.\n");
}

// Oluşturulan arşivi geri açma (-a modu)
void extract_archive(const char *archive_name, const char *target_dir) {
    FILE *arch = fopen(archive_name, "r");
    if (!arch) {
        printf("Hata: Arşiv dosyası açılamadı!\n");
        exit(1);
    }

    // İlk 10 byte'tan header boyutunu oku
    char len_str[11] = {0};
    if (fread(len_str, 1, 10, arch) != 10) {
        printf("Hata: Geçersiz arşiv formatı!\n");
        fclose(arch);
        exit(1);
    }
    long header_size = atol(len_str);

    // Header içeriği
    char *header = (char *)malloc(header_size + 1);
    if (fread(header, 1, (size_t)header_size, arch) != (size_t)header_size) {
        printf("Hata: Header okunamadı!\n");
        free(header);
        fclose(arch);
        exit(1);
    }
    header[header_size] = '\0';

    // Hedef klasör parametresi verilmişse oluşturma işlemi
    if (target_dir != NULL) {
        struct stat st = {0};
        if (stat(target_dir, &st) == -1) {
            #ifdef _WIN32
                mkdir(target_dir); // Windows uyumlu tek parametreli mkdir
            #else
                mkdir(target_dir, 0755); // Linux uyumlu çift parametreli mkdir
            #endif
        }
    }

    // Header string'ini ayrıştırma
    char *ptr = header;
    while ((ptr = strchr(ptr, '|')) != NULL) {
        ptr++; 
        char *end = strchr(ptr, '|');
        if (!end) break;

        int len = end - ptr;
        char record[512];
        strncpy(record, ptr, len);
        record[len] = '\0';

        char fname[256];
        unsigned int mode_octal;
        long fsize;
        
        
        if (sscanf(record, "%[^,],%o,%ld", fname, &mode_octal, &fsize) == 3) {
            char final_path[512];
            if (target_dir != NULL) {
                sprintf(final_path, "%s/%s", target_dir, fname);
            } else {
                strcpy(final_path, fname);
            }

            
            FILE *out = fopen(final_path, "w");
            if (out) {
                for (long i = 0; i < fsize; i++) {
                    int c = fgetc(arch);
                    if (c != EOF) {
                        fputc(c, out);
                    }
                }
                fclose(out);
                
                // Linux sistemlerde izinleri geri yükleme
                #ifndef _WIN32
                    chmod(final_path, mode_octal);
                #endif
                
                if (target_dir != NULL) {
                    printf("%s dizininde %s dosyası açıldı.\n", target_dir, fname);
                } else {
                    printf("%s dosyası açıldı.\n", fname);
                }
            }
        }
        ptr = end + 1; 
    }

    free(header);
    fclose(arch);
}

// Ana Giriş Fonksiyonu 
int main(int argc, char *argv[]) {
    if (argc < 4) {
        printf("Hata: Geçersiz parametre!\n");
        return 1;
    }

    if (strcmp(argv[1], "-b") == 0) {
        
        char *output_name = "a.sau"; 
        int file_count = 0;
        char *files[MAX_FILES];

        
        for (int i = 2; i < argc; i++) {
            if (strcmp(argv[i], "-o") == 0) {
                if (i + 1 < argc) {
                    output_name = argv[i + 1];
                    i++; 
                } else {
                    printf("Hata: -o parametresinden sonra dosya adı belirtilmedi!\n");
                    return 1;
                }
            } else {
                if (file_count < MAX_FILES) {
                    files[file_count++] = argv[i];
                }
            }
        }

        if (file_count == 0) {
            printf("Hata: Birleştirilecek girdi dosyası belirtilmedi!\n");
            return 1;
        }

        create_archive(file_count, files, output_name);

    } else if (strcmp(argv[1], "-a") == 0) {
        
        const char *archive_name = argv[2];
        const char *target_dir = (argc >= 4) ? argv[3] : NULL;

        extract_archive(archive_name, target_dir);

    } else {
        printf("Hata: Geçersiz parametre!\n");
        return 1;
    }

    return 0;
}