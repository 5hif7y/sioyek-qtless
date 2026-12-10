CXX ?= g++
CC ?= gcc

# -MMD -MP genera dependencias de cabeceras (.d). Sin ellas, editar compat.h
# (que incluyen todas las unidades) no recompila nada y el enlazado usa
# objetos obsoletos en silencio.
#
# LINUX_STANDARD_PATHS hace que configuracion y datos se lean de /etc/sioyek y
# /usr/share/sioyek, igual que el binario empaquetado. Sin el, el binario de
# desarrollo y el instalado se comportarian distinto.
CXXFLAGS ?= -std=c++20 -O0 -g -DSIOYEK_QT6 -DLINUX_STANDARD_PATHS -MMD -MP
CFLAGS ?= -O2 -MMD -MP

INCLUDES = -I. -Ipdf_viewer -Ipdf_viewer/synctex -Ifzf \
           $(shell pkg-config --cflags sdl2 epoxy freetype2 fontconfig libcurl mupdf sqlite3)

# libmupdf del sistema, enlazada dinamicamente. Sus propias entradas DT_NEEDED
# ya arrastran sus dependencias de terceros, asi que no hace falta pedir sus
# Libs.private (pkg-config --libs --static): solo anadia dependencias directas
# espurias (mujs, gumbo, openjp2, jbig2dec, jpeg, bz2, png, brotli...) al binario.
LIBS = -lSDL2 -lepoxy -lfreetype -lfontconfig -lcurl -lsqlite3 -lmupdf \
       -lpthread -lz -lm

CPP_SRCS = \
	pdf_viewer/main.cpp \
	pdf_viewer/main_widget.cpp \
	pdf_viewer/pdf_view_opengl_widget.cpp \
	pdf_viewer/ui.cpp \
	pdf_viewer/input.cpp \
	pdf_viewer/document.cpp \
	pdf_viewer/document_view.cpp \
	pdf_viewer/http_client.cpp \
	pdf_viewer/pdf_renderer.cpp \
	pdf_viewer/text_renderer.cpp \
	pdf_viewer/config.cpp \
	pdf_viewer/book.cpp \
	pdf_viewer/database.cpp \
	pdf_viewer/utils.cpp \
	pdf_viewer/coordinates.cpp \
	pdf_viewer/checksum.cpp \
	pdf_viewer/path.cpp \
	pdf_viewer/status_bar.cpp \
	pdf_viewer/new_file_checker.cpp \
	pdf_viewer/RunGuard.cpp \
	pdf_viewer/OpenWithApplication.cpp \
	pdf_viewer/platform/sdl_window.cpp \
	pdf_viewer/mysortfilterproxymodel.cpp

C_SRCS = \
	fzf/fzf.c \
	pdf_viewer/synctex/synctex_parser.c \
	pdf_viewer/synctex/synctex_parser_utils.c

OBJS = $(CPP_SRCS:.cpp=.o) $(C_SRCS:.c=.o)

all: sioyek

sioyek: $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJS) $(LIBS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

%.o: %.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

clean:
	rm -f $(OBJS) $(OBJS:.o=.d) sioyek

# Cabeceras de las que depende cada objeto, generadas por -MMD.
-include $(OBJS:.o=.d)

.PHONY: all clean
