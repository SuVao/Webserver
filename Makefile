

# ==============================================================================
#                                     CONFIG
# ==============================================================================

NAME        = webserv
CXX         = c++
CXXFLAGS    = -Wall -Wextra -Werror -std=c++98 -g3
# Flags de dependência: gera ficheiros .d para recompilar se o header mudar
DEPFLAGS    = -MMD -MP

# Pastas
SRC_DIR     = srcs
OBJ_DIR     = obj
INC_DIR     = inc

# ==============================================================================
#                                 SOURCE FILES
# ==============================================================================

SRC_FILES   = main.cpp \
              Webserv.cpp \
              Client.cpp \
              Config.cpp \
              Request.cpp \
              Server.cpp \
			  CGI.cpp

SRCS        = $(addprefix $(SRC_DIR)/, $(SRC_FILES))
OBJS        = $(addprefix $(OBJ_DIR)/, $(SRC_FILES:.cpp=.o))
DEPS        = $(OBJS:.o=.d)

RM          = rm -rf

RESET       = \033[0m
GREEN       = \033[32m
YELLOW      = \033[33m
BLUE        = \033[34m
BOLD        = \033[1m

# ==============================================================================
#                                     RULES
# ==============================================================================

all: $(NAME)

$(NAME): $(OBJS)
	@echo "$(YELLOW)$(BOLD)Linking $(NAME)...$(RESET)"
	@$(CXX) $(CXXFLAGS) $(OBJS) -o $(NAME)
	@echo "$(GREEN)$(BOLD)Build success! Executable: ./$(NAME)$(RESET)"

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp
	@mkdir -p $(dir $@)
	@echo "$(BLUE)Compiling:$(RESET) $<"
	@$(CXX) $(CXXFLAGS) $(DEPFLAGS) -I $(INC_DIR) -c $< -o $@

# Incluir dependências geradas (.d)
-include $(DEPS)

clean:
	@echo "$(YELLOW)Cleaning object files...$(RESET)"
	@$(RM) $(OBJ_DIR)

fclean: clean
	@echo "$(YELLOW)Removing executable...$(RESET)"
	@$(RM) $(NAME)

re: fclean all

# Regra extra para debugging com sanitizer (opcional)
sanitize: CXXFLAGS += -fsanitize=address -g3
sanitize: re
	@echo "$(GREEN)Compiled with AddressSanitizer!$(RESET)"

.PHONY: all clean fclean re sanitize
